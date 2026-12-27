/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

// SMBFile.cpp: implementation of the CSMBFile class.
//
//////////////////////////////////////////////////////////////////////

#include "SMBFile.h"

#include "PasswordManager.h"
#include "ServiceBroker.h"
#include "Util.h"
#include "filesystem/PlatformFileSystem.h"
#include "jobs/Job.h"
#include "jobs/JobManager.h"
#include "network/DNSNameCache.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>

// clang-format off
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
// clang-format on

using namespace XFILE;

namespace
{
constexpr int SMB_TCP_PORT = 445;
constexpr std::array<std::chrono::milliseconds, 3> SMB_RECONNECT_BACKOFF{
    std::chrono::milliseconds{100}, std::chrono::milliseconds{250}, std::chrono::milliseconds{500}};

bool AddOffset(int64_t base, int64_t offset, int64_t& result)
{
  if ((offset > 0 && base > std::numeric_limits<int64_t>::max() - offset) ||
      (offset < 0 && base < std::numeric_limits<int64_t>::min() - offset))
    return false;

  result = base + offset;
  return true;
}

int OpenCompound(CSmbContext& context, smb2_create_request& open, smb2_set_info_request* info)
{
  auto* client = context.Get();
  if (!client)
  {
    errno = ENOTCONN;
    return -1;
  }

  std::array<CSmbContext::Reply, 3> replies;
  const auto complete = [](smb2_context*, int status, void*, void* opaque)
  { *static_cast<CSmbContext::Reply*>(opaque) = {true, -nterror_to_errno(status), nullptr}; };
  open.impersonation_level = SMB2_IMPERSONATION_IMPERSONATION;
  open.share_access = SMB2_FILE_SHARE_READ | SMB2_FILE_SHARE_WRITE | SMB2_FILE_SHARE_DELETE;
  open.create_disposition = SMB2_FILE_OPEN;
  auto* request = smb2_cmd_create_async(client, &open, complete, &replies[0]);
  if (!request)
  {
    errno = EINVAL;
    return -1;
  }

  size_t count = 1;
  if (info)
  {
    std::memcpy(info->file_id, compound_file_id, SMB2_FD_SIZE);
    auto* set = smb2_cmd_set_info_async(client, info, complete, &replies[count++]);
    if (!set)
    {
      smb2_free_pdu(client, request);
      errno = EINVAL;
      return -1;
    }
    smb2_add_compound_pdu(client, request, set);
  }

  smb2_close_request close{};
  std::memcpy(close.file_id, compound_file_id, SMB2_FD_SIZE);
  auto* last = smb2_cmd_close_async(client, &close, complete, &replies[count++]);
  if (!last)
  {
    smb2_free_pdu(client, request);
    errno = EINVAL;
    return -1;
  }
  smb2_add_compound_pdu(client, request, last);
  smb2_queue_pdu(client, request);
  const std::span batch{replies.data(), count};
  if (!context.Wait(batch))
    return -1;
  for (const auto& reply : batch)
  {
    if (reply.status < 0)
    {
      errno = -reply.status;
      return -1;
    }
  }
  return 0;
}

void ToStat(const smb2_stat_64& info, struct stat& st, bool directory)
{
  st = {};
  st.st_mode = directory ? S_IFDIR | 0755 : S_IFREG | 0644;
#if LIBSMB2_MAJOR_VERSION >= 7
  if (info.smb2_attributes & SMB2_FILE_ATTRIBUTE_READONLY)
    st.st_mode &= ~S_IWUSR;
#endif
  st.st_size = info.smb2_size;
  st.st_ino = info.smb2_ino;
  st.st_nlink = info.smb2_nlink;
  st.st_atime = info.smb2_atime;
  st.st_mtime = info.smb2_mtime;
  st.st_ctime = info.smb2_ctime;
}

int GetSMBChunkSize()
{
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();

  if (!settings)
    return (64 * 1024);

  // Only SMBv2.1 and SMBv3 support large MTU.
  if (settings->GetInt(CSettings::SETTING_SMB_MINPROTOCOL) > 2)
  {
    return (settings->GetInt(CSettings::SETTING_SMB_CHUNKSIZE) * 1024);
  }

  return (64 * 1024);
}

class CLibsmb2FileOperations final : public SMBFileRecovery::ISMBFileOperations
{
public:
  CSmbContextLease GetContext(const CURL& url) override { return smb.GetContext(url); }
  CURL Resolve(const CURL& url) override { return CSMB::GetAuthenticatedUrl(url); }

  smb2fh* Open(CSmbContext& context, const CURL& url, int flags) override
  {
    m_chunkSize = flags == O_RDONLY ? GetSMBChunkSize() : 0;
    std::unique_lock lock(context);
    const auto reply = context.Call(smb2_open_async, CSMB::Path(url).c_str(), flags);
    return reply.status == 0 ? static_cast<smb2fh*>(reply.data) : nullptr;
  }

  int Close(CSmbContext& context, smb2fh* file) override
  {
    std::unique_lock lock(context);
    DiscardReadAhead(context);
    return context.Call(smb2_close_async, file).status < 0 ? -1 : 0;
  }

  ssize_t Read(CSmbContext& context, smb2fh* file, void* buffer, size_t size) override
  {
    std::unique_lock lock(context);
    const int64_t offset = Seek(context, file, 0, SEEK_CUR);
    if (offset < 0 || !size)
      return offset < 0 ? -1 : 0;
    if (m_readAhead.empty() && !context.WaitForReadAhead())
      return -1;

    // A single chunk is often a probe followed by a seek or close.
    const bool wholeChunk = m_chunkSize != 0 && size >= m_chunkSize;
    if (m_readAhead.empty() && wholeChunk && m_wholeChunkEnd == offset)
      FillReadAhead(context, file, offset);

    ssize_t bytes = m_readAhead.empty() ? ReadBatch(context, file, buffer, size, offset)
                                        : ReadAhead(context, file, buffer, size, offset);
    // libsmb2 can trim a request to zero when outstanding reads use all the connection's
    // credits. Retry once with the credits returned by the replies before reporting EOF.
    if (bytes == 0 && offset < m_fileSize && context.Get())
      bytes = ReadBatch(context, file, buffer, size, offset);
    m_wholeChunkEnd = wholeChunk && bytes > 0 ? offset + bytes : -1;
    return bytes;
  }

private:
  ssize_t ReadBatch(CSmbContext& context, smb2fh* file, void* buffer, size_t size, int64_t offset)
  {
    // libsmb2 schedules queued requests as credits become available. Keep the
    // callbacks and their disjoint slices of the caller's buffer alive together.
    std::array<CSmbContext::Reply, 4> replies;
    constexpr size_t credit = 64 * 1024;
    const size_t perRequest = smb2_get_dialect(context.Get()) == SMB2_VERSION_0202
                                  ? credit
                                  : ((size - 1) / (credit * replies.size()) + 1) * credit;
    const size_t chunk = std::min<size_t>(smb2_get_max_read_size(context.Get()), perRequest);
    if (!chunk)
    {
      errno = EIO;
      return -1;
    }
    size_t count = 0;
    for (size_t pos = 0; pos < size && count < replies.size(); pos += chunk)
    {
      auto& reply = replies[count++];
      const int status = smb2_pread_async(context.Get(), file, static_cast<uint8_t*>(buffer) + pos,
                                          std::min(chunk, size - pos), offset + pos,
                                          CSmbContext::Reply::Complete, &reply);
      if (status < 0)
      {
        reply = {true, status, nullptr};
        break;
      }
    }
    const std::span batch{replies.data(), count};
    if (!context.Wait(batch))
      return -1;

    // Replies may arrive out of order. Only the contiguous prefix advances the cursor.
    size_t bytes = 0;
    for (const auto& reply : batch)
    {
      if (reply.status < 0)
        break;
      bytes += reply.status;
      if (static_cast<size_t>(reply.status) < chunk)
        break;
    }
    if (Seek(context, file, offset + bytes, SEEK_SET) < 0)
      return -1;
    if (batch.front().status < 0)
    {
      errno = -batch.front().status;
      return -1;
    }
    return bytes;
  }

public:
  ssize_t Write(CSmbContext& context, smb2fh* file, const void* buffer, size_t size) override
  {
    std::unique_lock lock(context);
    const int64_t offset = Seek(context, file, 0, SEEK_CUR);
    if (offset < 0 || !context.WaitForReadAhead())
      return -1;
    const size_t maxWrite = smb2_get_max_write_size(context.Get());
    size_t written = 0;
    while (written < size)
    {
      const auto count = std::min(size - written, maxWrite);
      const auto reply =
          context.Call(smb2_pwrite_async, file, static_cast<const uint8_t*>(buffer) + written,
                       count, offset + written);
      if (reply.status <= 0)
      {
        if (reply.status == 0)
          errno = EIO;
        if (!written)
          return -1;
        break;
      }
      written += reply.status;
    }
    return written;
  }

  int64_t Seek(CSmbContext& context, smb2fh* file, int64_t offset, int whence) override
  {
    std::unique_lock lock(context);
    if (!context.Get())
    {
      errno = ENOTCONN;
      return -1;
    }
    if (!m_readAhead.empty())
    {
      // Even positional reads update libsmb2's cursor, in completion order.
      const auto& front = m_readAhead.front();
      const int64_t position = front.offset + front.consumed;
      if ((whence == SEEK_CUR && offset == 0) || (whence == SEEK_SET && offset == position))
        return position;
      DiscardReadAhead(context);
      if (!context.Get())
        return -1;
      smb2_lseek(context.Get(), file, position, SEEK_SET, nullptr);
    }
    if (whence == SEEK_END)
    {
      // smb2_lseek uses the size at open, which can be stale for a recording.
      struct stat st{};
      if (FStat(context, file, &st) < 0)
        return -1;
      if (!AddOffset(st.st_size, offset, offset))
      {
        errno = EOVERFLOW;
        return -1;
      }
      whence = SEEK_SET;
    }
    const auto result = smb2_lseek(context.Get(), file, offset, whence, nullptr);
    if (result < 0)
    {
      errno = -result;
      return -1;
    }
    return result;
  }

  int Stat(CSmbContext& context, const std::string& path, struct stat* buffer) override
  {
    std::unique_lock lock(context);
    smb2_stat_64 info{};
    if (context.Call(smb2_stat_async, path.c_str(), &info).status < 0)
      return -1;
    ToStat(info, *buffer, CSMB::IsDirectory(context, info, path));
    return context.Get() ? 0 : -1;
  }

  int FStat(CSmbContext& context, smb2fh* file, struct stat* buffer) override
  {
    std::unique_lock lock(context);
    smb2_stat_64 info{};
    if (context.Call(smb2_fstat_async, file, &info).status < 0)
      return -1;
    ToStat(info, *buffer, CSMB::IsDirectory(context, info, {}));
    m_fileSize = buffer->st_size;
    return 0;
  }

  int Truncate(CSmbContext& context, smb2fh* file, int64_t size) override
  {
    std::unique_lock lock(context);
    return context.Call(smb2_ftruncate_async, file, size).status < 0 ? -1 : 0;
  }

  int Unlink(CSmbContext& context, const std::string& path) override
  {
    std::unique_lock lock(context);
    return context.Call(smb2_unlink_async, path.c_str()).status < 0 ? -1 : 0;
  }

  int Rename(CSmbContext& context, const std::string& from, const std::string& to) override
  {
    std::unique_lock lock(context);
    // smb2_rename_async does not expose ReplaceIfExists. Ask the server to replace atomically.
    smb2_create_request open{};
    open.name = from.c_str();
    open.desired_access = SMB2_DELETE;
    std::string destination = to;
    std::ranges::replace(destination, '/', '\\');
    smb2_file_rename_info rename{1, reinterpret_cast<const uint8_t*>(destination.c_str())};
    smb2_set_info_request info{};
    info.info_type = SMB2_0_INFO_FILE;
    info.file_info_class = SMB2_FILE_RENAME_INFORMATION;
    info.input_data = &rename;
    return OpenCompound(context, open, &info);
  }

  void Abandon(CSmbContextLease context, smb2fh* /*file*/) override
  {
    {
      std::unique_lock lock(*context);
      DiscardReadAhead(*context);
    }
    smb.Abandon(std::move(context));
  }
  std::chrono::milliseconds AnswerWait() override
  {
    const auto settingsComponent = CServiceBroker::GetSettingsComponent();
    const auto advancedSettings =
        settingsComponent ? settingsComponent->GetAdvancedSettings() : nullptr;
    return 2 * std::chrono::seconds(advancedSettings ? advancedSettings->m_sambaclienttimeout : 30);
  }

private:
  struct ReadSlot
  {
    CSmbContext& context;
    int64_t offset;
    std::vector<uint8_t> buffer;
    size_t consumed{0};
    CSmbContext::Reply reply;
  };

  void FillReadAhead(CSmbContext& context,
                     smb2fh* file,
                     int64_t position,
                     std::vector<uint8_t> buffer = {})
  {
#if LIBSMB2_MAJOR_VERSION < 7
    // 6.x can send a zero-length read and miscount credits if the previous window used them all.
    if (context.HasPendingReads())
      return;
#endif
    constexpr size_t window = 512 * 1024;
    const size_t limit =
        smb2_get_dialect(context.Get()) == SMB2_VERSION_0202 ? 64 * 1024 : 128 * 1024;
    const size_t chunk =
        std::min<size_t>({m_chunkSize, limit, smb2_get_max_read_size(context.Get())});
    if (!chunk)
      return;

    int64_t offset = m_readAhead.empty()
                         ? position
                         : m_readAhead.back().offset + m_readAhead.back().buffer.size();
    while (m_readAhead.size() < window / chunk && offset < m_fileSize)
    {
      auto& slot = m_readAhead.emplace_back(context, offset);
      slot.buffer.swap(buffer);
      slot.buffer.resize(std::min<size_t>(chunk, m_fileSize - offset));
      const auto complete = [](smb2_context* client, int status, void* data, void* opaque)
      {
        auto& read = *static_cast<ReadSlot*>(opaque);
        CSmbContext::Reply::Complete(client, status, data, &read.reply);
        read.context.FinishReadAhead();
      };
      context.StartReadAhead();
      if (smb2_pread_async(context.Get(), file, slot.buffer.data(), slot.buffer.size(), offset,
                           complete, &slot) < 0)
      {
        context.FinishReadAhead();
        m_readAhead.pop_back();
        break;
      }
      offset += slot.buffer.size();
    }
  }

  ssize_t ReadAhead(CSmbContext& context, smb2fh* file, void* buffer, size_t size, int64_t offset)
  {
    size_t copied = 0;
    int error = 0;
    while (copied < size && !m_readAhead.empty())
    {
      auto& slot = m_readAhead.front();
      if (!context.Wait({&slot.reply, 1}) || slot.reply.status < 0)
      {
        error = context.Get() ? -slot.reply.status : errno;
        DiscardReadAhead(context);
        break;
      }

      const size_t bytes = std::min<size_t>(slot.reply.status - slot.consumed, size - copied);
      std::memcpy(static_cast<uint8_t*>(buffer) + copied, slot.buffer.data() + slot.consumed,
                  bytes);
      slot.consumed += bytes;
      copied += bytes;
      if (slot.consumed == static_cast<size_t>(slot.reply.status))
      {
        // A short reply leaves a gap before the next request.
        if (slot.consumed < slot.buffer.size())
        {
          DiscardReadAhead(context);
          break;
        }
        auto reusable = std::move(slot.buffer);
        m_readAhead.pop_front();
        FillReadAhead(context, file, offset + copied, std::move(reusable));
      }
    }

    if (m_readAhead.empty())
    {
      if (context.Get())
        smb2_lseek(context.Get(), file, offset + copied, SEEK_SET, nullptr);
    }
    else if (!context.Flush())
      m_readAhead.clear();

    if (!copied && error)
    {
      errno = error;
      return -1;
    }
    return copied;
  }

  void DiscardReadAhead(CSmbContext& context)
  {
    // libsmb2 may write into each buffer until its callback runs or the context is destroyed.
    for (auto& slot : m_readAhead)
    {
      if (!context.Get() || !context.Wait({&slot.reply, 1}))
        break;
    }
    m_readAhead.clear();
    m_wholeChunkEnd = -1;
  }

  std::deque<ReadSlot> m_readAhead;
  size_t m_chunkSize{0};
  int64_t m_fileSize{0};
  int64_t m_wholeChunkEnd{-1};
};

//! Runs a function as it goes
template<typename Function>
class CAtExit
{
public:
  explicit CAtExit(Function function) : m_function(std::move(function)) {}
  ~CAtExit() { m_function(); }
  CAtExit(const CAtExit&) = delete;
  CAtExit& operator=(const CAtExit&) = delete;

private:
  Function m_function;
};

enum class SeekStatus
{
  SUCCESS,
  ERROR,
  POSITION_INVALID,
};

SeekStatus SeekFileExactly(SMBFileRecovery::ISMBFileOperations& fileOperations,
                           CSmbContext& context,
                           smb2fh* file,
                           int64_t offset,
                           int whence,
                           int64_t& resolvedPosition)
{
  errno = 0;
  resolvedPosition = fileOperations.Seek(context, file, offset, whence);
  if (resolvedPosition < 0)
  {
    if (errno == 0)
      errno = EIO;
    return SeekStatus::ERROR;
  }

  if (whence == SEEK_SET)
  {
    if (resolvedPosition != offset)
    {
      errno = EIO;
      return SeekStatus::POSITION_INVALID;
    }

    errno = 0;
    return SeekStatus::SUCCESS;
  }

  if (whence != SEEK_END)
  {
    errno = EINVAL;
    return SeekStatus::ERROR;
  }

  errno = 0;
  const int64_t validatedPosition = fileOperations.Seek(context, file, resolvedPosition, SEEK_SET);
  if (validatedPosition != resolvedPosition)
  {
    if (validatedPosition >= 0)
      errno = EIO;
    else if (errno == 0)
      errno = EIO;
    return SeekStatus::POSITION_INVALID;
  }

  errno = 0;
  return SeekStatus::SUCCESS;
}

} // namespace

CSMB::~CSMB()
{
  Deinit();
}

void CSMB::Deinit()
{
  // The contexts without users are closed now, the others as their last user releases them. A
  // server that takes one session at a time would refuse a new one while an old one logs off, so a
  // checkout waits for those closes as for an idle context's.
  CloseRetired(m_pool.RetireAll(true));
}

void CSMB::Reset()
{
  // the unused ones, to close on a job, are taken out as the others are retired, so that none
  // released meanwhile closes on this thread, and counted as closing, as Deinit() has them
  std::vector<std::shared_ptr<CSmbContext>> unused = m_pool.RetireAll(true);
  CLog::Log(LOGDEBUG, "SMB: Calls get new contexts, {} unused ones close", unused.size());
  std::map<std::string, std::vector<std::shared_ptr<CSmbContext>>> servers;
  for (std::shared_ptr<CSmbContext>& context : unused)
    servers[context->GetKey()].push_back(std::move(context));
  for (auto& server : servers)
    CloseRetiredOnJob(std::move(server.second));
}

void CSMB::Abandon(CSmbContextLease context)
{
  std::shared_ptr<CSmbContext> unused = m_pool.RetireAndRelease(std::move(context));
  if (!unused)
    return;
  std::vector<std::shared_ptr<CSmbContext>> contexts;
  contexts.push_back(std::move(unused));
  CloseRetiredOnJob(std::move(contexts));
}

void CSMB::CloseRetiredOnJob(std::vector<std::shared_ptr<CSmbContext>> contexts)
{
  const auto jobManager = CServiceBroker::GetJobManager();
  if (!jobManager)
  {
    CloseRetired(std::move(contexts));
    return;
  }
  jobManager->Submit([this, contexts = std::move(contexts)]() mutable
                     { CloseRetired(std::move(contexts)); }, CJob::PRIORITY_DEDICATED);
}

void CSMB::CloseRetired(std::vector<std::shared_ptr<CSmbContext>> contexts)
{
  for (std::shared_ptr<CSmbContext>& context : contexts)
  {
    const std::string key = context->GetKey();
    context.reset();
    m_pool.Closed(key);
  }
}

std::string CSMB::GetServerKey(const CURL& url)
{
  const std::string& host = url.GetHostName();
  std::string key = StringUtils::ToLower(host);
  // an IPv6 address in brackets, so that its last group isn't taken for the port, and in one
  // spelling, so that its others share its contexts; its scope, an interface's name, is kept as
  // given
  if (host.find(':') != std::string::npos)
  {
    const size_t scope = host.find('%');
    const std::string zone = scope == std::string::npos ? "" : host.substr(scope);
    key = StringUtils::ToLower(host.substr(0, scope));
    in6_addr address{};
    std::array<char, INET6_ADDRSTRLEN> spelling{};
    if (inet_pton(AF_INET6, key.c_str(), &address) == 1 &&
        inet_ntop(AF_INET6, &address, spelling.data(), spelling.size()))
      key = spelling.data();
    key = "[" + key + zone + "]";
  }
  // without SMB's own port, which SMB connects to where a URL gives none, so that the server
  // has the one budget however its URLs are written
  if (url.HasPort() && url.GetPort() != SMB_TCP_PORT)
    key += StringUtils::Format(":{}", url.GetPort());
  return key;
}

bool CSMB::IsConnectionError(int error)
{
  switch (error)
  {
    case ETIMEDOUT:
    case ENETDOWN:
    case ENETUNREACH:
    case EHOSTDOWN:
    case EHOSTUNREACH:
      return true;
    default:
      return false;
  }
}

unsigned int CSMB::MaxContextsPerServer()
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  const auto advancedSettings =
      settingsComponent ? settingsComponent->GetAdvancedSettings() : nullptr;
  return advancedSettings ? std::max(advancedSettings->m_smbMaxConnections, 1u) : 1;
}

CSmbContextLease CSMB::GetContext(const CURL& url)
{
  const auto component = CServiceBroker::GetSettingsComponent();
  const auto settings = component->GetSettings();
  const auto& advanced = component->GetAdvancedSettings();
  const std::string key = GetServerKey(url);
  const bool server = url.GetShareName().empty();
  SmbSession session{server ? "IPC$" : url.GetShareName(),
                     url.GetDomain().empty() ? settings->GetString(CSettings::SETTING_SMB_WORKGROUP)
                                             : url.GetDomain(),
                     url.GetUserName(),
                     url.GetPassWord(),
                     settings->GetInt(CSettings::SETTING_SMB_MINPROTOCOL),
                     settings->GetInt(CSettings::SETTING_SMB_MAXPROTOCOL)};

  for (int attempt = 0; attempt < 2; ++attempt)
  {
    auto context = m_pool.Checkout(
        key, server ? 1 : MaxContextsPerServer(),
        [&] { return std::make_shared<CSmbContext>(key); }, session);
    if (!context)
      return {};
    if (context->Connect(advanced->m_sambaclienttimeout))
    {
      m_pool.Confirm(*context);
      return context;
    }

    const int error = errno;
    if (context->IsRetired() && attempt == 0)
      continue;
    const bool extra = context->IsExtra();
    // A timeout doesn't establish a session limit. Try a fresh connection once.
    if (extra && IsConnectionError(error) && attempt == 0)
    {
      m_pool.Retire(*context);
      continue;
    }
    if (extra && !IsConnectionError(error) && error != EACCES && error != ENOENT)
      m_pool.Refused(*context);
    else
      m_pool.Retire(*context);
    if (extra && error != EACCES && error != ENOENT)
    {
      auto existing = m_pool.ShareConfirmed(key, session);
      if (existing && existing->Connect(advanced->m_sambaclienttimeout))
        return existing;
    }
    errno = error;
    return {};
  }
  return {};
}

size_t CSMB::GetContexts(const CURL& url)
{
  return m_pool.Count(GetServerKey(GetResolvedUrl(url)));
}

size_t CSMB::GetMostConnections(const CURL& url)
{
  return m_pool.Peak(GetServerKey(GetResolvedUrl(url)));
}

std::string CSMB::Path(const CURL& url)
{
  const auto& file = url.GetFileName();
  const auto first = file.find_first_not_of('/', url.GetShareName().size());
  return first == std::string::npos ? ""
                                    : file.substr(first, file.find_last_not_of('/') - first + 1);
}

bool CSMB::IsDirectory(CSmbContext& context,
                       const smb2_stat_64& info,
                       const std::string& path,
                       const char* entry)
{
  if (info.smb2_type != SMB2_TYPE_LINK)
    return info.smb2_type == SMB2_TYPE_DIRECTORY;

  // libsmb2 reports directory junctions and file symlinks alike as links.
#if LIBSMB2_MAJOR_VERSION >= 7
  return (info.smb2_attributes & SMB2_FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
  // 6.x omits the attributes. Probe only links, without enumerating their contents.
  if (!entry && path.empty())
    return false;
  std::string link = path;
  if (entry)
  {
    if (!link.empty())
      link += '/';
    link += entry;
  }
  smb2_create_request open{};
  open.name = link.c_str();
  open.desired_access = SMB2_FILE_READ_ATTRIBUTES;
  open.create_options = SMB2_FILE_DIRECTORY_FILE | SMB2_FILE_OPEN_REPARSE_POINT;
  return OpenCompound(context, open, nullptr) == 0;
#endif
}

class CSMB::CMaintenanceJob : public CJob
{
public:
  explicit CMaintenanceJob(CSMB& smb) : m_smb(smb) {}
  // also where the job is cancelled before it ran
  ~CMaintenanceJob() override { m_smb.m_maintenancePending = false; }

  bool DoWork() override
  {
    m_smb.CloseIdleContexts();
    return true;
  }
  const char* GetType() const override { return "smbmaintenance"; }

private:
  CSMB& m_smb;
};

void CSMB::CheckIfIdle()
{
  // This is called from CApplication::ProcessSlow(), on the UI thread, which waits neither for the
  // pool, whose lock a checkout holds while it makes a context, nor for the servers a context logs
  // off from as it closes. A job takes the idle contexts and closes them.
  if (m_maintenancePending || !m_pool.HasExpired(std::chrono::steady_clock::now()))
    return;
  const auto jobManager = CServiceBroker::GetJobManager();
  if (!jobManager)
    return;
  m_maintenancePending = true;
  jobManager->AddJob(new CMaintenanceJob(*this), nullptr, CJob::PRIORITY_LOW);
}

void CSMB::CloseIdleContexts()
{
  // Leave the others available for reuse while closing each idle session.
  while (std::shared_ptr<CSmbContext> unused =
             m_pool.TakeOneUnused(std::chrono::steady_clock::now()))
  {
    const std::string key = unused->GetKey();
    CLog::Log(LOGDEBUG, "SMB: Closing a context of {} unused for a while", key);
    unused.reset();
    m_pool.Closed(key);
  }
}

CURL CSMB::GetResolvedUrl(const CURL& url)
{
  CURL tmpUrl(url);
  std::string resolvedHostName;

  // a name is left as it is where no name cache is registered, as in kodi-test
  const std::shared_ptr<CDNSNameCache> names = CServiceBroker::GetDNSNameCache();
  if (names && names->Lookup(tmpUrl.GetHostName(), resolvedHostName))
    tmpUrl.SetHostName(resolvedHostName);

  return tmpUrl;
}

CURL CSMB::GetAuthenticatedUrl(const CURL& url)
{
  CURL resolved = GetResolvedUrl(url);
  if (!url.GetPassWord().empty())
    return resolved;

  auto& passwords = CPasswordManager::GetInstance();
  CURL auth(url);
  if (!passwords.AuthenticateURL(auth))
  {
    auth = resolved;
    if (resolved.GetHostName() == url.GetHostName() || !passwords.AuthenticateURL(auth))
      return resolved;
  }
  if ((!url.GetUserName().empty() && url.GetUserName() != auth.GetUserName()) ||
      (!url.GetDomain().empty() && url.GetDomain() != auth.GetDomain()))
    return resolved;
  auth.SetHostName(resolved.GetHostName());
  return auth;
}

CSMB smb;

CSMBFile::CSMBFile()
  : m_defaultFileOperations(std::make_unique<CLibsmb2FileOperations>()),
    m_fileOperations(*m_defaultFileOperations)
{
}

CSMBFile::CSMBFile(SMBFileRecovery::ISMBFileOperations& fileOperations)
  : m_fileOperations(fileOperations)
{
}

CSMBFile::~CSMBFile()
{
  Close();
}

int64_t CSMBFile::GetPosition()
{
  std::unique_lock lock(m_lock);
  if (!m_file)
    return -1;
  return m_fileOperations.Seek(*m_context, m_file, 0, SEEK_CUR);
}

int64_t CSMBFile::GetLength()
{
  std::unique_lock lock(m_lock);
  if (!m_file && !m_reopenOnNextRead)
    return -1;
  return m_fileSize;
}

bool CSMBFile::Open(const CURL& url)
{
  Close();

  // we can't open files like smb://file.f or smb://server/file.f
  // if a file matches the if below return false, it can't exist on a samba share.
  if (!IsValidFile(url.GetFileName()))
  {
    CLog::Log(LOGINFO, "SMBFile->Open: Bad URL : '{}'", url.GetRedacted());
    return false;
  }

  std::unique_lock lock(m_lock);

  // Keep the URL used for reconnects password-free. Explicit credentials are
  // copied to the password manager after the initial open succeeds.
  m_url = CURL(url.GetWithoutUserDetails());
  m_url.SetDomain(url.GetDomain());
  m_url.SetUserName(url.GetUserName());

  const CURL auth = m_fileOperations.Resolve(url);
  // the file stays on this context until it is closed
  CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (context)
    m_file = m_fileOperations.Open(*context, auth, O_RDONLY);
  const int openErrno = errno;

  CLog::Log(LOGDEBUG, "CSMBFile::Open - opened {}, file {}", url.GetRedacted(),
            static_cast<const void*>(m_file));
  if (!m_file)
  {
    // write error to logfile
    CLog::Log(LOGERROR, "SMBFile->Open: Unable to open file : '{}'\nunix_err:'{:x}' error : '{}'",
              url.GetRedacted(), openErrno, strerror(openErrno));
    return false;
  }
  m_context = std::move(context);

  if (!url.GetPassWord().empty())
  {
    CPasswordManager& passwordManager = CPasswordManager::GetInstance();
    passwordManager.SaveAuthenticatedURL(url, false);

    const CURL& resolvedUrl = auth;
    if (resolvedUrl.GetHostName() != url.GetHostName())
      passwordManager.SaveAuthenticatedURL(resolvedUrl, false);
  }

  struct stat tmpBuffer;
  if (m_fileOperations.FStat(*m_context, m_file, &tmpBuffer) < 0)
  {
    m_fileOperations.Close(*m_context, m_file);
    m_file = nullptr;
    m_context.Reset();
    return false;
  }

  m_fileSize = tmpBuffer.st_size;

  int64_t ret = m_fileOperations.Seek(*m_context, m_file, 0, SEEK_SET);
  if (ret < 0)
  {
    m_fileOperations.Close(*m_context, m_file);
    m_file = nullptr;
    m_context.Reset();
    return false;
  }

  m_reopenEnabled = true;
  m_reopenOnNextRead = false;
  m_readPosition = ret;
  ++m_positionGeneration;
  m_reopenInProgressGeneration = 0;
  ResetRecoveryStateLocked();

  // We've successfully opened the file!
  return true;
}

bool CSMBFile::Exists(const CURL& url)
{
  // we can't open files like smb://file.f or smb://server/file.f
  // if a file matches the if below return false, it can't exist on a samba share.
  if (!IsValidFile(url.GetFileName()))
    return false;

  const CURL auth = m_fileOperations.Resolve(url);

  struct stat info;

  const CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (!context)
    return false;
  int iResult = m_fileOperations.Stat(*context, CSMB::Path(auth), &info);

  if (iResult < 0)
    return false;
  return true;
}

int CSMBFile::Stat(struct __stat64* buffer)
{
  struct stat tmpBuffer = {};

  std::unique_lock lock(m_lock);
  if (!m_file)
    return -1;
  int iResult = m_fileOperations.FStat(*m_context, m_file, &tmpBuffer);
  if (iResult == 0)
    m_fileSize = tmpBuffer.st_size;
  CUtil::StatToStat64(buffer, &tmpBuffer);
  return iResult;
}

int CSMBFile::Stat(const CURL& url, struct __stat64* buffer)
{
  const CURL auth = m_fileOperations.Resolve(url);

  const CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (!context)
    return -1;
  struct stat tmpBuffer = {};
  int iResult = m_fileOperations.Stat(*context, CSMB::Path(auth), &tmpBuffer);
  CUtil::StatToStat64(buffer, &tmpBuffer);
  return iResult;
}

int CSMBFile::Truncate(int64_t size)
{
  std::unique_lock lock(m_lock);
  if (!m_file || size < 0 || m_fileOperations.Truncate(*m_context, m_file, size) < 0)
    return -1;
  m_fileSize = size;
  return 0;
}

bool CSMBFile::CanAttemptRecoveryLocked()
{
  if (!m_reopenEnabled || (m_recoveryAttempts >= SMB_RECONNECT_BACKOFF.size() &&
                           !AwaitingAnswerLocked(m_lastRecoveryError)))
  {
    m_reopenEnabled = false;
    m_reopenOnNextRead = false;
    errno = m_lastRecoveryError != 0 ? m_lastRecoveryError : EIO;
    return false;
  }

  return true;
}

bool CSMBFile::BeginRecoveryAttemptLocked()
{
  if (!CanAttemptRecoveryLocked())
    return false;
  ++m_recoveryAttempts;
  return true;
}

void CSMBFile::ResetRecoveryStateLocked()
{
  m_recoveryAttempts = 0;
  m_lastRecoveryError = 0;
  m_answerDeadline = {};
}

void CSMBFile::LetGoOfFailedFileLocked(smb2fh* file, int error)
{
  if (!CSMB::IsConnectionError(error))
  {
    m_fileOperations.Close(*m_context, file);
    return;
  }
  // Allow the network to return after wake without waiting for a close on the dead connection.
  if (m_answerDeadline == std::chrono::steady_clock::time_point{})
    m_answerDeadline = std::chrono::steady_clock::now() + m_fileOperations.AnswerWait();
  m_fileOperations.Abandon(std::move(m_context), file);
}

bool CSMBFile::MayRetryReopenLocked(int error) const
{
  return SMBFileRecovery::IsReconnectableReadError(error) || AwaitingAnswerLocked(error);
}

bool CSMBFile::AwaitingAnswerLocked(int error) const
{
  // A tunnel or forward that takes the connection, as an SSH tunnel or a VPN client may, can drop
  // it while the server can't be reached, as a reset, rather than leave it without an answer
  return (CSMB::IsConnectionError(error) || SMBFileRecovery::IsReconnectableReadError(error)) &&
         std::chrono::steady_clock::now() < m_answerDeadline;
}

std::chrono::milliseconds CSMBFile::RecoveryBackoffLocked() const
{
  // the longest, once the attempts are spent and an answer is awaited
  return SMB_RECONNECT_BACKOFF[std::min<size_t>(m_recoveryAttempts,
                                                SMB_RECONNECT_BACKOFF.size() - 1)];
}

bool CSMBFile::ReopenAtPositionLocked(int64_t offset,
                                      int whence,
                                      const CURL& reopenPath,
                                      int64_t& resolvedPosition)
{
  if (!m_reopenEnabled)
  {
    errno = EINVAL;
    return false;
  }

  // A context the pool no longer hands out, as after Deinit(), is left for another of the server's
  if (!m_context || m_context->IsRetired())
  {
    m_context = m_fileOperations.GetContext(reopenPath);
    if (!m_context)
    {
      if (!errno)
        errno = ENOTCONN;
      return false;
    }
  }

  errno = 0;
  smb2fh* const newFile = m_fileOperations.Open(*m_context, reopenPath, O_RDONLY);
  if (!newFile)
  {
    if (errno == 0)
      errno = EIO;
    return false;
  }

  struct stat tmpBuffer = {};
  errno = 0;
  const bool fileSizeAvailable = m_fileOperations.FStat(*m_context, newFile, &tmpBuffer) == 0;
  if (fileSizeAvailable)
    m_fileSize = tmpBuffer.st_size;

  if (SeekFileExactly(m_fileOperations, *m_context, newFile, offset, whence, resolvedPosition) !=
      SeekStatus::SUCCESS)
  {
    const int seekErrno = errno;
    LetGoOfFailedFileLocked(newFile, seekErrno);
    errno = seekErrno;
    return false;
  }

  m_file = newFile;
  return true;
}

void CSMBFile::ReleaseContextIfDone(std::unique_lock<CCriticalSection>& lock)
{
  if (!lock.owns_lock())
    lock.lock();
  if (!m_file && !m_reopenEnabled)
    m_context.Reset();
}

ssize_t CSMBFile::Read(void* lpBuf, size_t uiBufSize)
{
  if (uiBufSize > SSIZE_MAX)
    uiBufSize = SSIZE_MAX;

  // libass probes readability with a zero-length read and a null buffer.
  std::unique_lock lock(m_lock);
  const CAtExit releaseIfDone{[this, &lock] { ReleaseContextIfDone(lock); }};
  if (uiBufSize == 0)
    return !m_file ? -1 : 0;

  if (!m_file)
  {
    if (!m_reopenOnNextRead)
      return -1;
    if (m_reopenInProgressGeneration != 0)
    {
      errno = EAGAIN;
      return -1;
    }

    const CURL reopenUrl = m_url;
    const int64_t reopenOffset = m_readPosition;
    const uint64_t reopenGeneration = m_positionGeneration;
    m_reopenInProgressGeneration = reopenGeneration;
    lock.unlock();
    const CURL reopenPath = m_fileOperations.Resolve(reopenUrl);
    lock.lock();

    if (!m_reopenOnNextRead || m_positionGeneration != reopenGeneration ||
        m_reopenInProgressGeneration != reopenGeneration)
    {
      errno = ECANCELED;
      return -1;
    }

    int64_t resolvedPosition = -1;
    if (!BeginRecoveryAttemptLocked() ||
        !ReopenAtPositionLocked(reopenOffset, SEEK_SET, reopenPath, resolvedPosition))
    {
      const int reopenErrno = errno != 0 ? errno : EIO;
      m_lastRecoveryError = reopenErrno;
      if (!MayRetryReopenLocked(reopenErrno))
      {
        m_reopenEnabled = false;
        m_reopenOnNextRead = false;
      }
      if (m_reopenInProgressGeneration == reopenGeneration)
        m_reopenInProgressGeneration = 0;
      errno = reopenErrno;
      return -1;
    }
    m_reopenOnNextRead = false;
    m_reopenInProgressGeneration = 0;
  }

  const int64_t failedReadOffset = m_readPosition;
  auto readLocked = [&]()
  {
    errno = 0;
    ssize_t result = m_fileOperations.Read(*m_context, m_file, lpBuf, uiBufSize);
    int readErrno = result < 0 ? errno : 0;

    if (m_allowRetry && result < 0 && readErrno == EINVAL)
    {
      CLog::Log(LOGERROR, "{} - Error( {}, {}, {} ) - Retrying", __FUNCTION__, result, readErrno,
                strerror(readErrno));
      errno = 0;
      result = m_fileOperations.Read(*m_context, m_file, lpBuf, uiBufSize);
      readErrno = result < 0 ? errno : 0;
    }

    if (result < 0 && readErrno == 0)
      readErrno = EIO;
    errno = readErrno;
    return result;
  };

  ssize_t bytesRead = readLocked();
  if (bytesRead > 0)
  {
    m_readPosition += bytesRead;
    ResetRecoveryStateLocked();
    return bytesRead;
  }

  int readErrno = errno;
  const bool unexpectedEof =
      bytesRead == 0 && !SMBFileRecovery::IsValidEof(failedReadOffset, m_fileSize);
  if (!m_reopenEnabled || (!unexpectedEof && !SMBFileRecovery::IsReconnectableReadError(readErrno)))
  {
    if (bytesRead == 0 && !unexpectedEof)
      ResetRecoveryStateLocked();
    if (bytesRead < 0)
      CLog::Log(LOGERROR, "{} - Error( {}, {}, {} )", __FUNCTION__, bytesRead, readErrno,
                strerror(readErrno));
    errno = readErrno;
    return bytesRead;
  }

  const int originalReadErrno = unexpectedEof ? EIO : readErrno;
  m_lastRecoveryError = originalReadErrno;
  const uint64_t recoveryGeneration = m_positionGeneration;

  if (!m_allowRetry)
  {
    // Let the caller schedule retries, but ensure its next Read() reopens the connection instead of
    // using the failed descriptor again.
    smb2fh* const failedFile = m_file;
    m_file = nullptr;
    m_reopenOnNextRead = true;
    m_reopenInProgressGeneration = 0;
    LetGoOfFailedFileLocked(failedFile, originalReadErrno);
    errno = originalReadErrno;
    return bytesRead;
  }

  int finalErrno = originalReadErrno;
  const CURL reopenUrl = m_url;
  smb2fh* const failedFile = m_file;
  m_file = nullptr;
  m_reopenOnNextRead = true;
  m_reopenInProgressGeneration = recoveryGeneration;
  LetGoOfFailedFileLocked(failedFile, originalReadErrno);
  errno = originalReadErrno;
  lock.unlock();

  unsigned int attempts = 0;
  while (true)
  {
    lock.lock();
    if (!m_reopenOnNextRead || m_positionGeneration != recoveryGeneration || m_file ||
        m_reopenInProgressGeneration != recoveryGeneration)
    {
      lock.unlock();
      errno = ECANCELED;
      return -1;
    }

    if (!CanAttemptRecoveryLocked())
    {
      finalErrno = errno;
      attempts = m_recoveryAttempts;
      lock.unlock();
      break;
    }

    const auto backoff = RecoveryBackoffLocked();
    lock.unlock();
    std::this_thread::sleep_for(backoff);
    const CURL reopenPath = m_fileOperations.Resolve(reopenUrl);
    lock.lock();

    if (!m_reopenOnNextRead || m_positionGeneration != recoveryGeneration || m_file ||
        m_reopenInProgressGeneration != recoveryGeneration)
    {
      lock.unlock();
      errno = ECANCELED;
      return -1;
    }

    if (!BeginRecoveryAttemptLocked())
    {
      finalErrno = errno;
      attempts = m_recoveryAttempts;
      lock.unlock();
      break;
    }
    attempts = m_recoveryAttempts;

    int64_t resolvedPosition = -1;
    if (!ReopenAtPositionLocked(failedReadOffset, SEEK_SET, reopenPath, resolvedPosition))
    {
      finalErrno = errno != 0 ? errno : EIO;
      m_lastRecoveryError = finalErrno;
      const bool retry = MayRetryReopenLocked(finalErrno);
      lock.unlock();
      if (!retry)
        break;
      continue;
    }

    bytesRead = readLocked();
    readErrno = errno;
    if (bytesRead > 0)
    {
      m_reopenOnNextRead = false;
      m_reopenInProgressGeneration = 0;
      m_readPosition += bytesRead;
      ResetRecoveryStateLocked();
      CLog::Log(LOGWARNING, "SMB read recovered at offset {} on attempt {}", failedReadOffset,
                attempts);
      errno = 0;
      return bytesRead;
    }

    if (bytesRead == 0 && SMBFileRecovery::IsValidEof(failedReadOffset, m_fileSize))
    {
      m_reopenOnNextRead = false;
      m_reopenInProgressGeneration = 0;
      ResetRecoveryStateLocked();
      CLog::Log(LOGWARNING, "SMB read recovered at offset {} on attempt {}", failedReadOffset,
                attempts);
      errno = 0;
      return 0;
    }

    const bool retryUnexpectedEof = bytesRead == 0;
    finalErrno = retryUnexpectedEof ? originalReadErrno : readErrno;
    m_lastRecoveryError = finalErrno;
    smb2fh* const replacementFile = m_file;
    m_file = nullptr;
    // an end too soon is the server's answer: no more is awaited
    if (retryUnexpectedEof)
      m_answerDeadline = {};
    LetGoOfFailedFileLocked(replacementFile, retryUnexpectedEof ? EIO : readErrno);
    errno = finalErrno;
    const bool retry = retryUnexpectedEof || MayRetryReopenLocked(finalErrno);
    lock.unlock();

    if (!retry)
      break;
  }

  lock.lock();
  if (m_positionGeneration != recoveryGeneration)
  {
    lock.unlock();
    errno = ECANCELED;
    return -1;
  }
  m_file = nullptr;
  m_reopenEnabled = false;
  m_reopenOnNextRead = false;
  if (m_reopenInProgressGeneration == recoveryGeneration)
    m_reopenInProgressGeneration = 0;
  m_lastRecoveryError = finalErrno;
  lock.unlock();

  CLog::Log(LOGERROR, "SMB read recovery failed at offset {} after {} attempts: errno {}",
            failedReadOffset, attempts, finalErrno);
  errno = finalErrno;

  return -1;
}

int64_t CSMBFile::Seek(int64_t iFilePosition, int iWhence)
{
  std::unique_lock lock(m_lock);
  const CAtExit releaseIfDone{[this, &lock] { ReleaseContextIfDone(lock); }};
  if (m_file && !m_reopenEnabled)
    return m_fileOperations.Seek(*m_context, m_file, iFilePosition, iWhence);

  const bool seekFromEnd = iWhence == SEEK_END;
  int64_t target = iFilePosition;
  if (iWhence == SEEK_CUR)
  {
    if (!AddOffset(m_readPosition, iFilePosition, target))
    {
      errno = EOVERFLOW;
      return -1;
    }
  }
  else if (iWhence != SEEK_SET && !seekFromEnd)
  {
    errno = EINVAL;
    return -1;
  }

  if (!seekFromEnd && target < 0)
  {
    errno = EINVAL;
    return -1;
  }

  if (m_file)
  {
    int64_t resolvedPosition = -1;
    const SeekStatus seekStatus =
        SeekFileExactly(m_fileOperations, *m_context, m_file, seekFromEnd ? iFilePosition : target,
                        seekFromEnd ? SEEK_END : SEEK_SET, resolvedPosition);
    if (seekStatus == SeekStatus::SUCCESS)
    {
      target = resolvedPosition;
      if (seekFromEnd)
      {
        struct stat tmpBuffer = {};
        if (m_fileOperations.FStat(*m_context, m_file, &tmpBuffer) == 0)
          m_fileSize = tmpBuffer.st_size;
      }
      m_readPosition = target;
      ++m_positionGeneration;
      errno = 0;
      return target;
    }

    const int seekErrno = errno != 0 ? errno : EIO;
    if (seekStatus == SeekStatus::POSITION_INVALID &&
        !SMBFileRecovery::IsReconnectableReadError(seekErrno))
    {
      smb2fh* const failedFile = m_file;
      m_file = nullptr;
      m_reopenEnabled = false;
      m_reopenOnNextRead = false;
      m_reopenInProgressGeneration = 0;
      m_lastRecoveryError = seekErrno;
      ++m_positionGeneration;
      LetGoOfFailedFileLocked(failedFile, seekErrno);
      errno = seekErrno;
      return -1;
    }

    if (!SMBFileRecovery::IsReconnectableReadError(seekErrno))
    {
      CLog::Log(LOGERROR, "{} - Error( {}, {}, {} )", __FUNCTION__, resolvedPosition, seekErrno,
                strerror(seekErrno));
      errno = seekErrno;
      return -1;
    }

    smb2fh* const failedFile = m_file;
    m_lastRecoveryError = seekErrno;
    m_file = nullptr;
    m_reopenOnNextRead = true;
    LetGoOfFailedFileLocked(failedFile, seekErrno);
  }
  else if (!m_reopenEnabled || !m_reopenOnNextRead)
  {
    return -1;
  }

  const uint64_t seekGeneration = ++m_positionGeneration;
  m_reopenInProgressGeneration = seekGeneration;
  const CURL reopenUrl = m_url;
  int finalErrno = m_lastRecoveryError != 0 ? m_lastRecoveryError : EIO;
  unsigned int attempts = 0;

  while (true)
  {
    if (!CanAttemptRecoveryLocked())
    {
      finalErrno = errno;
      attempts = m_recoveryAttempts;
      break;
    }

    const auto backoff = RecoveryBackoffLocked();
    lock.unlock();
    std::this_thread::sleep_for(backoff);
    const CURL reopenPath = m_fileOperations.Resolve(reopenUrl);
    lock.lock();

    if (!m_reopenOnNextRead || m_positionGeneration != seekGeneration || m_file ||
        m_reopenInProgressGeneration != seekGeneration)
    {
      errno = ECANCELED;
      return -1;
    }

    if (!BeginRecoveryAttemptLocked())
    {
      finalErrno = errno;
      attempts = m_recoveryAttempts;
      break;
    }
    attempts = m_recoveryAttempts;

    int64_t resolvedPosition = -1;
    if (ReopenAtPositionLocked(seekFromEnd ? iFilePosition : target,
                               seekFromEnd ? SEEK_END : SEEK_SET, reopenPath, resolvedPosition))
    {
      target = resolvedPosition;
      m_readPosition = target;
      m_reopenOnNextRead = false;
      m_reopenInProgressGeneration = 0;
      CLog::Log(LOGWARNING, "SMB seek recovered at offset {} on attempt {}", target, attempts);
      errno = 0;
      return target;
    }

    finalErrno = errno != 0 ? errno : EIO;
    m_lastRecoveryError = finalErrno;
    if (!MayRetryReopenLocked(finalErrno))
    {
      m_reopenEnabled = false;
      m_reopenOnNextRead = false;
      break;
    }
  }

  m_file = nullptr;
  m_reopenEnabled = false;
  m_reopenOnNextRead = false;
  if (m_reopenInProgressGeneration == seekGeneration)
    m_reopenInProgressGeneration = 0;
  m_lastRecoveryError = finalErrno;
  CLog::Log(LOGERROR, "SMB seek recovery failed at offset {} after {} attempts: errno {}", target,
            attempts, finalErrno);
  errno = finalErrno;
  return -1;
}

void CSMBFile::Close()
{
  std::unique_lock lock(m_lock);

  smb2fh* const file = m_file;
  m_file = nullptr;
  m_reopenEnabled = false;
  m_reopenOnNextRead = false;
  m_reopenInProgressGeneration = 0;
  m_readPosition = 0;
  ++m_positionGeneration;
  ResetRecoveryStateLocked();

  if (file && m_context)
  {
    CLog::Log(LOGDEBUG, "CSMBFile::Close closing file {}", static_cast<const void*>(file));
    m_fileOperations.Close(*m_context, file);
  }
  m_context.Reset();
}

ssize_t CSMBFile::Write(const void* lpBuf, size_t uiBufSize)
{
  std::unique_lock lock(m_lock);
  if (!m_file)
    return -1;

  const auto written =
      m_fileOperations.Write(*m_context, m_file, lpBuf, std::min<size_t>(uiBufSize, SSIZE_MAX));
  if (written > 0)
    m_fileSize = std::max(m_fileSize, m_fileOperations.Seek(*m_context, m_file, 0, SEEK_CUR));
  return written;
}

bool CSMBFile::Delete(const CURL& url)
{
  const CURL auth = m_fileOperations.Resolve(url);

  const CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (!context)
    return false;

  int result = m_fileOperations.Unlink(*context, CSMB::Path(auth));

  if (result != 0)
    CLog::Log(LOGERROR, "{} - Error( {} )", __FUNCTION__, strerror(errno));

  return (result == 0);
}

bool CSMBFile::Rename(const CURL& url, const CURL& urlnew)
{
  const CURL auth = m_fileOperations.Resolve(url);
  const CURL to = m_fileOperations.Resolve(urlnew);
  if (CSMB::GetServerKey(auth) != CSMB::GetServerKey(to) ||
      !StringUtils::EqualsNoCase(auth.GetShareName(), to.GetShareName()))
  {
    errno = EXDEV;
    return false;
  }
  const CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (!context)
    return false;

  int result = m_fileOperations.Rename(*context, CSMB::Path(auth), CSMB::Path(to));

  if (result != 0)
    CLog::Log(LOGERROR, "{} - Error( {} )", __FUNCTION__, strerror(errno));

  return (result == 0);
}

bool CSMBFile::OpenForWrite(const CURL& url, bool bOverWrite)
{
  Close();

  // we can't open files like smb://file.f or smb://server/file.f
  // if a file matches the if below return false, it can't exist on a samba share.
  if (!IsValidFile(url.GetFileName()))
    return false;

  const CURL auth = m_fileOperations.Resolve(url);
  std::unique_lock lock(m_lock);
  CSmbContextLease context = m_fileOperations.GetContext(auth);
  if (!context)
    return false;

  if (bOverWrite)
  {
    CLog::Log(LOGWARNING, "SMBFile::OpenForWrite() called with overwriting enabled! - {}",
              url.GetRedacted());
    m_file = m_fileOperations.Open(*context, auth, O_WRONLY | O_CREAT | O_TRUNC);
  }
  else
  {
    m_file = m_fileOperations.Open(*context, auth, O_RDWR);
  }

  if (!m_file)
  {
    const int openErrno = errno;
    // write error to logfile
    CLog::Log(LOGERROR, "SMBFile->Open: Unable to open file : '{}'\nunix_err:'{:x}' error : '{}'",
              url.GetRedacted(), openErrno, strerror(openErrno));
    return false;
  }

  m_fileSize = 0;
  if (!bOverWrite)
  {
    struct stat st{};
    if (m_fileOperations.FStat(*context, m_file, &st) == 0)
      m_fileSize = st.st_size;
  }
  // the file stays on this context until it is closed
  m_context = std::move(context);
  // We've successfully opened the file!
  return true;
}

bool CSMBFile::IsValidFile(const std::string& strFileName)
{
  if (strFileName.find('/') == std::string::npos || /* doesn't have sharename */
      StringUtils::EndsWith(strFileName, "/.") || /* not current folder */
      StringUtils::EndsWith(strFileName, "/..")) /* not parent folder */
    return false;
  return true;
}

int CSMBFile::IoControl(IOControl request, void* param)
{
  if (request == IOControl::SEEK_POSSIBLE)
    return 1;

  if (request == IOControl::SET_RETRY)
  {
    m_allowRetry = *(bool*)param;
    return 0;
  }

  return -1;
}

int CSMBFile::GetChunkSize()
{
  return GetSMBChunkSize();
}

IFile* XFILE::CreateSMBFile()
{
  return new CSMBFile();
}
