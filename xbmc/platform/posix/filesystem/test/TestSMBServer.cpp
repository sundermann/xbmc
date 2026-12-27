/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "FileItem.h"
#include "FileItemList.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "jobs/JobManager.h"
#include "network/DNSNameCache.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/lib/Setting.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/Variant.h"
#include "utils/log.h"

#include "platform/posix/filesystem/SMBDirectory.h"
#include "platform/posix/filesystem/SMBFile.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <gtest/gtest.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

// clang-format off
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
// clang-format on

using namespace XFILE;

/*
 Against a real SMB server, where KODI_TEST_SMB_ROOT names a folder of a share that the tests may
 write to, as smb://user:password@server/share/folder/. Each test works in a folder of its own
 there, which it removes.
*/
namespace
{
constexpr size_t FILES = 6;
constexpr size_t FILE_SIZE = 300 * 1024 + 17;

std::string Root()
{
  const char* root = std::getenv("KODI_TEST_SMB_ROOT");
  return root ? root : "";
}

uint8_t ByteOf(size_t file, size_t offset)
{
  return static_cast<uint8_t>((offset * 31 + file * 7 + offset / 4096) & 0xff);
}

class TestSMBServer : public testing::Test
{
protected:
  void SetUp() override
  {
    if (Root().empty())
      GTEST_SKIP() << "KODI_TEST_SMB_ROOT names no share folder to test in";

    // a folder of this run's own, removed only by it
    const std::string folder = URIUtils::AddFileToFolder(
        Root(), StringUtils::Format("kodi-test-{}-{}", StringUtils::CreateUUID(),
                                    testing::UnitTest::GetInstance()->current_test_info()->name()));
    ASSERT_TRUE(MakeFolder(folder)) << CURL::GetRedacted(folder) << " can't be made, or exists";
    m_folder = folder;
    URIUtils::AddSlashAtEnd(m_folder);

    for (size_t file = 0; file < FILES; ++file)
    {
      std::vector<uint8_t> content(FILE_SIZE);
      for (size_t offset = 0; offset < FILE_SIZE; ++offset)
        content[offset] = ByteOf(file, offset);
      CSMBFile writer;
      ASSERT_TRUE(writer.OpenForWrite(CURL{FilePath(file)}, true));
      size_t written = 0;
      while (written < content.size())
      {
        const ssize_t result = writer.Write(content.data() + written,
                                            std::min<size_t>(64 * 1024, FILE_SIZE - written));
        ASSERT_GT(result, 0);
        written += static_cast<size_t>(result);
      }
    }
  }

  void TearDown() override
  {
    if (m_folder.empty())
      return;
    CSMBFile file;
    for (size_t index = 0; index < FILES; ++index)
      file.Delete(CURL{FilePath(index)});
    CSMBDirectory directory;
    EXPECT_TRUE(directory.Remove(CURL{m_folder}));
  }

  // Makes folder, and fails where it exists, which CSMBDirectory::Create() takes for made
  static bool MakeFolder(const std::string& folder)
  {
    const CURL url = CSMB::GetResolvedUrl(CURL{folder});
    const auto context = smb.GetContext(url);
    if (!context)
      return false;
    std::unique_lock lock(*context);
    return context->Call(smb2_mkdir_async, CSMB::Path(url).c_str()).status == 0;
  }

  std::string FilePath(size_t file) const
  {
    return URIUtils::AddFileToFolder(m_folder, StringUtils::Format("file{}.bin", file));
  }

  //! Reads a file whole in chunks of chunkSize, and says whether it holds what was written
  static ::testing::AssertionResult ReadsBack(const std::string& path,
                                              size_t file,
                                              size_t chunkSize)
  {
    CSMBFile reader;
    if (!reader.Open(CURL{path}))
      return ::testing::AssertionFailure() << "can't open " << CURL::GetRedacted(path);
    if (reader.GetLength() != static_cast<int64_t>(FILE_SIZE))
      return ::testing::AssertionFailure() << "length " << reader.GetLength();

    std::vector<uint8_t> buffer(chunkSize);
    size_t offset = 0;
    while (true)
    {
      const ssize_t result = reader.Read(buffer.data(), buffer.size());
      if (result < 0)
        return ::testing::AssertionFailure() << "read failed at " << offset << ", errno " << errno;
      if (result == 0)
        break;
      for (ssize_t i = 0; i < result; ++i, ++offset)
        if (buffer[i] != ByteOf(file, offset))
          return ::testing::AssertionFailure() << "wrong byte at " << offset;
    }
    if (offset != FILE_SIZE)
      return ::testing::AssertionFailure() << "read " << offset << " bytes";
    return ::testing::AssertionSuccess();
  }

  int ManyThreadsAtOnce();

  std::string m_folder;
};
} // namespace

TEST(TestSMBSettings, ProtocolBoundsRejectLegacySmb1)
{
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  for (const auto& id : {CSettings::SETTING_SMB_MINPROTOCOL, CSettings::SETTING_SMB_MAXPROTOCOL})
  {
    const auto setting = settings->GetSetting(id);
    ASSERT_TRUE(setting);
    EXPECT_FALSE(setting->CheckValidity("1"));
    for (const auto* version : {"0", "2", "21", "3"})
      EXPECT_TRUE(setting->CheckValidity(version));
  }
}

TEST_F(TestSMBServer, AFolderWrittenIsListedStatedAndReadBack)
{
  CSMBDirectory directory;
  CFileItemList items;
  ASSERT_TRUE(directory.GetDirectory(CURL{m_folder}, items));
  ASSERT_EQ(static_cast<int>(FILES), items.Size());

  std::map<std::string, int64_t> listed;
  for (const auto& item : items)
    listed[item->GetLabel()] = item->GetSize();
  for (size_t file = 0; file < FILES; ++file)
  {
    const std::string name = StringUtils::Format("file{}.bin", file);
    ASSERT_TRUE(listed.contains(name)) << name;
    EXPECT_EQ(static_cast<int64_t>(FILE_SIZE), listed[name]);

    CSMBFile stat;
    struct __stat64 info = {};
    ASSERT_EQ(0, stat.Stat(CURL{FilePath(file)}, &info));
    EXPECT_EQ(static_cast<int64_t>(FILE_SIZE), info.st_size);
    EXPECT_TRUE(stat.Exists(CURL{FilePath(file)}));

    EXPECT_TRUE(ReadsBack(FilePath(file), file, 64 * 1024));
  }

  EXPECT_TRUE(directory.Exists(CURL{m_folder}));
  CSMBFile missing;
  EXPECT_FALSE(missing.Exists(CURL{URIUtils::AddFileToFolder(m_folder, "missing.bin")}));
}

// As the device wakes from sleep: calls get new contexts at once, and a file open on an old one
// reads on
TEST_F(TestSMBServer, AResetGivesCallsNewContexts)
{
  CSMBFile open;
  ASSERT_TRUE(open.Open(CURL{FilePath(0)}));
  ASSERT_TRUE(ReadsBack(FilePath(1), 1, 64 * 1024));
  ASSERT_GE(smb.GetContexts(CURL{m_folder}), 1u);

  smb.Reset();
  EXPECT_EQ(0u, smb.GetContexts(CURL{m_folder}));
  EXPECT_TRUE(ReadsBack(FilePath(1), 1, 64 * 1024));
  EXPECT_EQ(1u, smb.GetContexts(CURL{m_folder}));
  std::array<char, 100> buffer{};
  EXPECT_EQ(static_cast<ssize_t>(buffer.size()), open.Read(buffer.data(), buffer.size()));
}

TEST_F(TestSMBServer, AFileSeeksAndReadsWhereItWasTold)
{
  CSMBFile reader;
  ASSERT_TRUE(reader.Open(CURL{FilePath(2)}));
  std::array<uint8_t, 1000> buffer{};
  for (const int64_t offset : {int64_t{200000}, int64_t{12}, int64_t{FILE_SIZE - 1000}})
  {
    ASSERT_EQ(offset, reader.Seek(offset, SEEK_SET));
    ASSERT_EQ(static_cast<ssize_t>(buffer.size()), reader.Read(buffer.data(), buffer.size()));
    for (size_t i = 0; i < buffer.size(); ++i)
      ASSERT_EQ(ByteOf(2, offset + i), buffer[i]) << "at " << offset + i;
  }
  EXPECT_EQ(0, reader.Read(buffer.data(), buffer.size()));
}

TEST_F(TestSMBServer, PipelinedReadsAdvanceByTheContiguousBytesThroughEof)
{
  CSMBFile file;
  ASSERT_TRUE(file.Open(CURL{FilePath(1)}));
  std::vector<uint8_t> data(256 * 1024);
  const auto offset = FILE_SIZE - 160 * 1024 - 7;
  ASSERT_EQ(offset, file.Seek(offset));
  ASSERT_EQ(FILE_SIZE - offset, file.Read(data.data(), data.size()));
  EXPECT_EQ(FILE_SIZE, file.GetPosition());
  for (size_t i = 0; i < FILE_SIZE - offset; ++i)
    ASSERT_EQ(ByteOf(1, offset + i), data[i]) << i;
  EXPECT_EQ(0, file.Read(data.data(), data.size()));
  EXPECT_TRUE(ReadsBack(FilePath(1), 1, file.GetChunkSize()));
}

TEST_F(TestSMBServer, LargeWriteAndRenamePreserveFileContents)
{
  CSMBFile file;
  const CURL original{FilePath(0)};
  const CURL renamed{URIUtils::AddFileToFolder(m_folder, "50% off #1.bin")};
  ASSERT_TRUE(file.OpenForWrite(original, true));
  std::vector<uint8_t> data(1024 * 1024 + 17);
  for (size_t i = 0; i < data.size(); ++i)
    data[i] = ByteOf(0, i);
  ASSERT_EQ(data.size(), file.Write(data.data(), data.size()));
  EXPECT_EQ(data.size(), file.GetLength());
  file.Close();
  ASSERT_TRUE(file.Rename(original, renamed));
  EXPECT_FALSE(file.Exists(original));
  ASSERT_TRUE(file.Open(renamed));
  std::vector<uint8_t> result(data.size());
  size_t offset = 0;
  while (offset < result.size())
  {
    const auto read = file.Read(result.data() + offset, result.size() - offset);
    ASSERT_GT(read, 0);
    offset += read;
  }
  EXPECT_EQ(data, result);
  file.Close();
  ASSERT_TRUE(file.Rename(renamed, original));
}

TEST_F(TestSMBServer, DistinguishesDirectoryJunctionsFromFileLinks)
{
  const CURL folder{m_folder};
  const auto context = smb.GetContext(folder);
  ASSERT_TRUE(context);
  std::unique_lock lock(*context);
  smb2_stat_64 info{};
  info.smb2_type = SMB2_TYPE_LINK;
#if LIBSMB2_MAJOR_VERSION >= 7
  info.smb2_attributes = SMB2_FILE_ATTRIBUTE_REPARSE_POINT | SMB2_FILE_ATTRIBUTE_DIRECTORY;
#endif
  const auto path = CSMB::Path(folder);
  EXPECT_TRUE(CSMB::IsDirectory(*context, info, path));
#if LIBSMB2_MAJOR_VERSION >= 7
  info.smb2_attributes = SMB2_FILE_ATTRIBUTE_REPARSE_POINT;
#endif
  EXPECT_FALSE(CSMB::IsDirectory(*context, info, path, "file0.bin"));
}

TEST_F(TestSMBServer, RenameReplacesAnExistingFile)
{
  CSMBFile file;
  const CURL from{FilePath(0)};
  const CURL to{FilePath(1)};
  ASSERT_TRUE(file.Rename(from, to));
  EXPECT_FALSE(file.Exists(from));
  EXPECT_TRUE(ReadsBack(FilePath(1), 0, file.GetChunkSize()));
  EXPECT_FALSE(file.Rename(from, to));
  EXPECT_TRUE(ReadsBack(FilePath(1), 0, file.GetChunkSize()));
}

TEST_F(TestSMBServer, SeekEndUsesTheNewSizeAfterTruncate)
{
  CSMBFile file;
  const CURL url{FilePath(0)};
  ASSERT_TRUE(file.OpenForWrite(url));
  ASSERT_EQ(0, file.Truncate(100));
  EXPECT_EQ(95, file.Seek(-5, SEEK_END));
  ASSERT_EQ(5, file.Write("abcde", 5));
  file.Close();
  ASSERT_TRUE(file.Open(url));
  ASSERT_EQ(95, file.Seek(-5, SEEK_END));
  std::array<char, 5> buffer{};
  ASSERT_EQ(5, file.Read(buffer.data(), buffer.size()));
  EXPECT_EQ("abcde", std::string(buffer.data(), buffer.size()));
}

namespace
{
//! Kodi's SMB component logging on, for as long as it lives
class CSambaLogging
{
public:
  CSambaLogging()
    : m_settings(CServiceBroker::GetSettingsComponent()->GetSettings()),
      m_extraLogging(m_settings->GetBool(CSettings::SETTING_DEBUG_EXTRALOGGING)),
      m_components(m_settings->GetList(CSettings::SETTING_DEBUG_SETEXTRALOGLEVEL))
  {
    m_settings->SetBool(CSettings::SETTING_DEBUG_EXTRALOGGING, true);
    m_settings->SetList(CSettings::SETTING_DEBUG_SETEXTRALOGLEVEL, {CVariant{LOGSAMBA}});
    CServiceBroker::GetLogging().OnSettingsLoaded();
  }
  ~CSambaLogging()
  {
    m_settings->SetBool(CSettings::SETTING_DEBUG_EXTRALOGGING, m_extraLogging);
    m_settings->SetList(CSettings::SETTING_DEBUG_SETEXTRALOGLEVEL, m_components);
    CServiceBroker::GetLogging().OnSettingsLoaded();
  }
  CSambaLogging(const CSambaLogging&) = delete;
  CSambaLogging& operator=(const CSambaLogging&) = delete;

private:
  const std::shared_ptr<CSettings> m_settings;
  const bool m_extraLogging;
  const std::vector<CVariant> m_components;
};
} // namespace

// Listings, stats, opens and reads on many threads at once, on a server's several contexts
TEST_F(TestSMBServer, ManyThreadsListStatAndReadAtOnce)
{
  EXPECT_EQ(0, ManyThreadsAtOnce());
}

TEST_F(TestSMBServer, ManyThreadsListStatAndReadAtOnceWhileSambaLogs)
{
  smb.Deinit(); // contexts that log
  {
    const CSambaLogging logging;
    EXPECT_EQ(0, ManyThreadsAtOnce());
  }
  smb.Deinit();
}

TEST_F(TestSMBServer, ManyThreadsStatOpenAndListNamesOutsideAsciiAtOnce)
{
  constexpr int NAMED = 8;
  // U+A789 as in "In Lockdown꞉", an en dash and e acute
  const auto path = [this](int file)
  {
    return URIUtils::AddFileToFolder(
        m_folder, StringUtils::Format(
                      "In Lockdown\xEA\x9E\x89 Episode {} \xE2\x80\x93 Caf\xC3\xA9.bin", file));
  };
  const std::vector<uint8_t> content(64 * 1024, 0x5a);
  // removed however the test ends, before the folder they are in
  struct CRemove
  {
    ~CRemove()
    {
      for (int file = 0; file < NAMED; ++file)
        CSMBFile().Delete(CURL{m_path(file)});
    }
    const std::function<std::string(int)> m_path;
  } const removal{path};
  for (int file = 0; file < NAMED; ++file)
  {
    CSMBFile writer;
    ASSERT_TRUE(writer.OpenForWrite(CURL{path(file)}, true));
    size_t written = 0;
    while (written < content.size())
    {
      const ssize_t result = writer.Write(content.data() + written, content.size() - written);
      ASSERT_GT(result, 0);
      written += static_cast<size_t>(result);
    }
  }

  constexpr int THREADS = 8;
  constexpr int ROUNDS = 400;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int thread = 0; thread < THREADS; ++thread)
  {
    threads.emplace_back(
        [&, thread]
        {
          std::vector<uint8_t> buffer(content.size());
          for (int round = 0; round < ROUNDS; ++round)
          {
            const int file = (thread + round) % NAMED;
            CSMBFile stat;
            struct __stat64 info = {};
            if (stat.Stat(CURL{path(file)}, &info) != 0 ||
                info.st_size != static_cast<int64_t>(content.size()))
              ++failures;
            CSMBFile reader;
            size_t read = 0;
            if (reader.Open(CURL{path(file)}))
            {
              ssize_t result = 0;
              while (read < buffer.size() &&
                     (result = reader.Read(buffer.data() + read, buffer.size() - read)) > 0)
                read += static_cast<size_t>(result);
            }
            if (read != content.size())
              ++failures;
            if (round % 10 == 0)
            {
              CSMBDirectory directory;
              CFileItemList items;
              if (!directory.GetDirectory(CURL{m_folder}, items) ||
                  items.Size() != static_cast<int>(FILES) + NAMED)
                ++failures;
            }
          }
        });
  }
  for (auto& thread : threads)
    thread.join();
  EXPECT_EQ(0, failures.load());
}

//! Listings, stats, opens and reads on many threads at once \return the failures
int TestSMBServer::ManyThreadsAtOnce()
{
  constexpr int THREADS = 8;
  constexpr int ROUNDS = 6;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int thread = 0; thread < THREADS; ++thread)
  {
    threads.emplace_back(
        [this, thread, &failures]
        {
          for (int round = 0; round < ROUNDS; ++round)
          {
            const size_t file = static_cast<size_t>(thread + round) % FILES;
            CSMBDirectory directory;
            CFileItemList items;
            if (!directory.GetDirectory(CURL{m_folder}, items) ||
                items.Size() != static_cast<int>(FILES))
              ++failures;
            CSMBFile stat;
            struct __stat64 info = {};
            if (stat.Stat(CURL{FilePath(file)}, &info) != 0 ||
                info.st_size != static_cast<int64_t>(FILE_SIZE))
              ++failures;
            if (!ReadsBack(FilePath(file), file, (thread % 2 == 0 ? 64 : 1024) * 1024))
              ++failures;
          }
        });
  }
  for (auto& thread : threads)
    thread.join();
  return failures;
}

TEST_F(TestSMBServer, DeinitClosesIdleConnectionsWhileAnotherIsInUse)
{
  if (CSMB::MaxContextsPerServer() < 2)
    GTEST_SKIP() << "needs two connections";

  const CURL server{m_folder};
  smb.Deinit();
  const auto held = smb.GetContext(server);
  ASSERT_TRUE(held);
  int idleSocket;
  {
    const auto idle = smb.GetContext(server);
    ASSERT_TRUE(idle);
    ASSERT_NE(&*held, &*idle);
    std::unique_lock lock(*idle);
    idleSocket = smb2_get_fd(idle->Get());
    ASSERT_GE(idleSocket, 0);
  }

  smb.Deinit();
  EXPECT_EQ(-1, fcntl(idleSocket, F_GETFD));
  EXPECT_EQ(EBADF, errno);
  std::unique_lock lock(*held);
  EXPECT_EQ(0, held->Call(smb2_echo_async).status);
}

// A share the server doesn't have says nothing of the sessions it takes
TEST_F(TestSMBServer, AMissingShareLimitsNoneOfTheServersContexts)
{
  if (CSMB::MaxContextsPerServer() < 3)
    GTEST_SKIP() << "the server's third context would never be asked for";
  smb.Deinit(); // the contexts start afresh

  {
    // each holds its context, so the stat that follows asks for a third
    std::vector<std::unique_ptr<CSMBFile>> files;
    for (size_t file = 0; file < 2; ++file)
    {
      files.push_back(std::make_unique<CSMBFile>());
      ASSERT_TRUE(files.back()->Open(CURL{FilePath(file)}));
    }
    CURL missing{Root()};
    missing.SetFileName("kodi-test-no-such-share/file.bin");
    CSMBFile stat;
    struct __stat64 info = {};
    EXPECT_NE(0, stat.Stat(missing, &info));

    // the third context is kept for the next call, rather than the server held to two
    files.push_back(std::make_unique<CSMBFile>());
    ASSERT_TRUE(files.back()->Open(CURL{FilePath(2)}));
    EXPECT_EQ(3u, smb.GetContexts(CURL{Root()}));
  }
  smb.Deinit();
}

namespace
{
/*!
 \brief A relay on the loopback to a server. It passes every connection on, or where answerOnce only
 its first, and gives every later one no answer, as a server that doesn't answer in time does. Once
 it falls silent, the connections made until then pass nothing on either way, and stay open, as one
 that died across a device's sleep does.
 */
class CRelay
{
public:
  explicit CRelay(const CURL& server, bool answerOnce = false) : m_answerOnce(answerOnce)
  {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    const std::string port{std::to_string(server.HasPort() ? server.GetPort() : 445)};
    if (getaddrinfo(server.GetHostName().c_str(), port.c_str(), &hints, &found) != 0)
      return;
    m_server = *reinterpret_cast<const sockaddr_in*>(found->ai_addr);
    freeaddrinfo(found);

    m_listener = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t length = sizeof(address);
    if (m_listener < 0 || bind(m_listener, reinterpret_cast<sockaddr*>(&address), length) != 0 ||
        listen(m_listener, 8) != 0 ||
        getsockname(m_listener, reinterpret_cast<sockaddr*>(&address), &length) != 0)
      return;
    m_port = ntohs(address.sin_port);
    m_accepting = std::thread{[this] { Accept(); }};
  }

  ~CRelay()
  {
    m_stop = true;
    if (m_accepting.joinable())
      m_accepting.join();
    for (const int socket : m_sockets)
      shutdown(socket, SHUT_RDWR);
    for (std::thread& pump : m_pumps)
      pump.join();
    for (const int socket : m_sockets)
      close(socket);
    if (m_listener >= 0)
      close(m_listener);
  }

  CRelay(const CRelay&) = delete;
  CRelay& operator=(const CRelay&) = delete;

  uint16_t Port() const { return m_port; }
  //! The connections made to the relay so far
  int Connections() const { return m_connections; }
  size_t BytesForwarded() const { return m_bytesForwarded; }
  //! The connections made so far pass nothing on from now on
  void FallSilent() { m_silentBelow = m_connections.load(); }
  void Disconnect() { shutdown(m_client, SHUT_RDWR); }
  void SetDelay(std::chrono::milliseconds delay) { m_delay = delay; }

private:
  void Accept()
  {
    while (!m_stop)
    {
      pollfd listening{m_listener, POLLIN, 0};
      if (poll(&listening, 1, 100) <= 0)
        continue;
      const int client = accept(m_listener, nullptr, nullptr);
      if (client < 0)
        continue;
      m_sockets.push_back(client);
      m_client = client;
      const int connection = m_connections++;
      if (m_answerOnce && connection > 0)
        continue;
      const int server = socket(AF_INET, SOCK_STREAM, 0);
      if (server < 0)
        continue;
      m_sockets.push_back(server);
      if (connect(server, reinterpret_cast<const sockaddr*>(&m_server), sizeof(m_server)) != 0)
        continue;
      m_pumps.emplace_back([this, client, server, connection]
                           { Pump(client, server, connection); });
      m_pumps.emplace_back([this, client, server, connection]
                           { Pump(server, client, connection); });
    }
  }

  void Pump(int from, int to, int connection)
  {
    std::array<char, 64 * 1024> buffer;
    ssize_t received;
    while ((received = recv(from, buffer.data(), buffer.size(), 0)) > 0)
    {
      if (connection < m_silentBelow)
        continue;
      std::this_thread::sleep_for(m_delay.load());
      m_bytesForwarded += received;
      for (ssize_t sent = 0; sent < received;)
      {
        const ssize_t result = send(to, buffer.data() + sent, received - sent, MSG_NOSIGNAL);
        if (result <= 0)
          return;
        sent += result;
      }
    }
    shutdown(to, SHUT_WR);
  }

  const bool m_answerOnce;
  sockaddr_in m_server{};
  int m_listener{-1};
  uint16_t m_port{0};
  std::atomic<bool> m_stop{false};
  std::atomic<int> m_connections{0};
  std::atomic<int> m_client{-1};
  std::atomic<size_t> m_bytesForwarded{0};
  std::atomic<int> m_silentBelow{0};
  std::atomic<std::chrono::milliseconds> m_delay{std::chrono::milliseconds{0}};
  std::vector<int> m_sockets;
  std::vector<std::thread> m_pumps;
  std::thread m_accepting;
};

//! the client timeout, in seconds, for the contexts made while it is held, as none made before
//! are kept
class CTimeoutForTest
{
public:
  explicit CTimeoutForTest(int seconds)
    : m_timeout(
          CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_sambaclienttimeout),
      m_before(m_timeout)
  {
    m_timeout = seconds;
    smb.Deinit();
  }
  ~CTimeoutForTest()
  {
    smb.Deinit();
    m_timeout = m_before;
  }
  CTimeoutForTest(const CTimeoutForTest&) = delete;
  CTimeoutForTest& operator=(const CTimeoutForTest&) = delete;

private:
  int& m_timeout;
  const int m_before;
};

//! A job manager while it is held, where there is none, as in kodi-test: contexts close on jobs
class CJobManagerForTest
{
public:
  CJobManagerForTest()
  {
    if (CServiceBroker::GetJobManager())
      return;
    CServiceBroker::RegisterJobManager(std::make_shared<CJobManager>());
    m_registered = true;
  }
  ~CJobManagerForTest()
  {
    if (!m_registered)
      return;
    // waits for the jobs under way
    CServiceBroker::GetJobManager()->CancelJobs();
    CServiceBroker::UnregisterJobManager();
  }
  CJobManagerForTest(const CJobManagerForTest&) = delete;
  CJobManagerForTest& operator=(const CJobManagerForTest&) = delete;

private:
  bool m_registered{false};
};
} // namespace

// A context whose check of a share gets no answer, as across a device's sleep, isn't refused: the
// share is asked again, and where that gets no answer either, the context goes and the server isn't
// held to the contexts it has
TEST_F(TestSMBServer, AContextWhoseCheckGetsNoAnswerGoesWithoutLimitingTheServer)
{
  if (CSMB::MaxContextsPerServer() < 2)
    GTEST_SKIP() << "the server's second context would never be asked for";
  CRelay relay{CURL{Root()}, true};
  ASSERT_NE(0, relay.Port());
  CURL relayed{m_folder};
  relayed.SetHostName("127.0.0.1");
  relayed.SetPort(relay.Port());
  // a check without an answer waits the client timeout out
  const CTimeoutForTest timeout{2};

  // holds the server's first context, so the stat that follows asks for another
  CSMBFile open;
  ASSERT_TRUE(open.Open(CURL{URIUtils::AddFileToFolder(relayed.Get(), "file0.bin")}));
  const CURL path{URIUtils::AddFileToFolder(relayed.Get(), "file1.bin")};
  CSMBFile stat;
  struct __stat64 info = {};
  EXPECT_EQ(0, stat.Stat(path, &info));
  // the first context's, then the second context's check, and the check again
  EXPECT_EQ(3, relay.Connections());
  EXPECT_EQ(1u, smb.GetContexts(relayed));

  // the next call beside the open file asks for another context again
  EXPECT_EQ(0, stat.Stat(path, &info));
  EXPECT_EQ(5, relay.Connections());
}

TEST_F(TestSMBServer, ReconnectsWhenAnIdleSessionWasClosed)
{
  CRelay relay{CURL{Root()}};
  ASSERT_NE(0, relay.Port());
  CURL url{FilePath(0)};
  url.SetHostName("127.0.0.1");
  url.SetPort(relay.Port());

  CSMBFile file;
  ASSERT_TRUE(file.Exists(url));
  relay.Disconnect();
  EXPECT_TRUE(file.Exists(url));
  EXPECT_EQ(2, relay.Connections());
}

TEST_F(TestSMBServer, ListingContinuesWhileTheServerIsReplying)
{
  CRelay relay{CURL{Root()}};
  ASSERT_NE(0, relay.Port());
  CURL url{m_folder};
  url.SetHostName("127.0.0.1");
  url.SetPort(relay.Port());
  const CTimeoutForTest timeout{1};
  CSMBDirectory directory;
  ASSERT_TRUE(directory.Exists(url));

  // The timeout is shorter than the whole listing but longer than any one round trip.
  relay.SetDelay(std::chrono::milliseconds{200});
  CFileItemList items;
  ASSERT_TRUE(directory.GetDirectory(url, items));
  EXPECT_EQ(static_cast<int>(FILES), items.Size());
}

TEST_F(TestSMBServer, PausingDoesNotExpireReadAhead)
{
  const CTimeoutForTest timeout{1};
  CSMBFile file;
  const CURL url{FilePath(0)};
  const size_t chunk = file.GetChunkSize();
  ASSERT_TRUE(file.OpenForWrite(url));
  ASSERT_EQ(0, file.Truncate(8 * chunk));
  file.Close();
  ASSERT_TRUE(file.Open(url));
  bool retry = false;
  ASSERT_EQ(0, file.IoControl(IOControl::SET_RETRY, &retry));
  std::vector<uint8_t> buffer(chunk);
  ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
  ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
  std::this_thread::sleep_for(std::chrono::seconds{2});
  size_t remaining = 4 * chunk;
  while (remaining)
  {
    const auto read = file.Read(buffer.data(), std::min(chunk, remaining));
    ASSERT_GT(read, 0);
    remaining -= read;
  }
  EXPECT_EQ(6 * chunk, file.GetPosition());
}

TEST_F(TestSMBServer, ReadAheadDoesNotBlockWritesOnTheSameSession)
{
  CSMBFile reader;
  CSMBFile writer;
  const CURL source{FilePath(0)};
  const CURL destination{FilePath(1)};
  const size_t chunk = reader.GetChunkSize();
  ASSERT_TRUE(writer.OpenForWrite(source));
  ASSERT_EQ(0, writer.Truncate(8 * chunk));
  writer.Close();

  smb.Deinit();
  auto& limit = CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_smbMaxConnections;
  const auto saved = limit;
  limit = 1;
  const bool opened = reader.Open(source) && writer.OpenForWrite(destination, true);
  limit = saved;
  ASSERT_TRUE(opened);
  ASSERT_EQ(1u, smb.GetContexts(source));

  std::vector<uint8_t> buffer(chunk);
  ASSERT_EQ(chunk, reader.Read(buffer.data(), chunk));
  ASSERT_EQ(chunk, reader.Read(buffer.data(), chunk));
  ASSERT_EQ(chunk, writer.Write(buffer.data(), chunk));
  // A subsequent large write must still respect the server's credit limit.
  const std::vector<uint8_t> more(1024 * 1024, 0x5a);
  ASSERT_EQ(more.size(), writer.Write(more.data(), more.size()));
  writer.Close();
  ASSERT_TRUE(writer.Open(destination));
  ASSERT_EQ(chunk + more.size(), writer.GetLength());
  std::vector<uint8_t> copy(chunk);
  ASSERT_EQ(chunk, writer.Read(copy.data(), chunk));
  EXPECT_EQ(buffer, copy);
}

TEST_F(TestSMBServer, SequentialReadsKeepAWindowInFlightUntilSeek)
{
  CSMBFile file;
  const size_t chunk = file.GetChunkSize();
  constexpr size_t window = 512 * 1024;
  std::vector<uint8_t> data(5 * chunk + window + 17);
  for (size_t i = 0; i < data.size(); ++i)
    data[i] = ByteOf(0, i);
  ASSERT_TRUE(file.OpenForWrite(CURL{FilePath(0)}, true));
  ASSERT_EQ(data.size(), file.Write(data.data(), data.size()));
  file.Close();

  CRelay relay{CURL{Root()}};
  ASSERT_NE(0, relay.Port());
  CURL url{FilePath(0)};
  url.SetHostName("127.0.0.1");
  url.SetPort(relay.Port());
  ASSERT_TRUE(file.Open(url));
  std::vector<uint8_t> buffer(chunk);
  const size_t start = relay.BytesForwarded();
  ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
  ASSERT_EQ(0, file.Seek(0));
  const size_t probeBytes = relay.BytesForwarded() - start;
  EXPECT_LT(probeBytes, chunk + 16 * 1024);

  bool retry = false;
  ASSERT_EQ(0, file.IoControl(IOControl::SET_RETRY, &retry));
  const size_t streamStart = relay.BytesForwarded();
  for (size_t i = 0; i < 2; ++i)
  {
    ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
    ASSERT_TRUE(std::equal(buffer.begin(), buffer.end(), data.begin() + i * chunk));
  }
  ASSERT_EQ(0, file.Seek(0));

  // Seeking drains the extra requests. Server credits can limit how much data they return.
  EXPECT_GT(relay.BytesForwarded() - streamStart, 2 * probeBytes);
  EXPECT_LT(relay.BytesForwarded() - streamStart, 2 * chunk + window + 16 * 1024);

  size_t offset = 0;
  while (offset < 3 * chunk)
  {
    const auto read = file.Read(buffer.data(), std::min(chunk, 3 * chunk - offset));
    ASSERT_GT(read, 0);
    ASSERT_TRUE(std::equal(buffer.begin(), buffer.begin() + read, data.begin() + offset));
    offset += read;
  }
  struct __stat64 info{};
  ASSERT_EQ(0, file.Stat(&info));
  EXPECT_EQ(offset, file.GetPosition());
  EXPECT_EQ(offset, file.Seek(0, SEEK_CUR));
  ASSERT_EQ(17, file.Read(buffer.data(), 17));
  ASSERT_TRUE(std::equal(buffer.begin(), buffer.begin() + 17, data.begin() + offset));
  ASSERT_EQ(offset - 1, file.Seek(-18, SEEK_CUR));
  ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
  EXPECT_TRUE(std::equal(buffer.begin(), buffer.end(), data.begin() + offset - 1));
  ASSERT_EQ(chunk, file.Read(buffer.data(), chunk));
  file.Close();
}

// Reopening after wake should cost only one client timeout.
TEST_F(TestSMBServer, AFileWhoseReadGetsNoAnswerReadsOnWithoutWaitingForItsClose)
{
  const CJobManagerForTest jobs;
  CRelay relay{CURL{Root()}};
  ASSERT_NE(0, relay.Port());
  CURL relayed{m_folder};
  relayed.SetHostName("127.0.0.1");
  relayed.SetPort(relay.Port());
  constexpr int TIMEOUT = 3;
  const CTimeoutForTest timeout{TIMEOUT};

  CSMBFile file;
  ASSERT_TRUE(file.Open(CURL{URIUtils::AddFileToFolder(relayed.Get(), "file0.bin")}));
  std::vector<uint8_t> buffer(std::min<size_t>(file.GetChunkSize(), FILE_SIZE / 2));
  ASSERT_EQ(static_cast<ssize_t>(buffer.size()), file.Read(buffer.data(), buffer.size()));

  relay.FallSilent();
  const auto start = std::chrono::steady_clock::now();
  ASSERT_EQ(static_cast<ssize_t>(buffer.size()), file.Read(buffer.data(), buffer.size()));
  const auto took = std::chrono::steady_clock::now() - start;
  for (size_t i = 0; i < buffer.size(); ++i)
    ASSERT_EQ(ByteOf(0, buffer.size() + i), buffer[i]) << "at " << buffer.size() + i;
  // the read's own timeout, and a checkout's wait for the old context's close, up to
  // CSmbContextPool::CLOSE_WAIT: not the close's two timeouts
  EXPECT_LT(took, std::chrono::seconds{2 * TIMEOUT + 1});
  EXPECT_EQ(2, relay.Connections());
}

// A server with more shares than Kodi keeps connected to, as a desktop Windows one with its limit of
// 20 sessions can be, where KODI_TEST_SMB_SERVER names one with 17 or more shares named many*
class TestSMBManyShares : public testing::Test
{
protected:
  void SetUp() override
  {
    const char* server = std::getenv("KODI_TEST_SMB_SERVER");
    if (!server)
      GTEST_SKIP() << "KODI_TEST_SMB_SERVER names no server with many shares";
    m_server = server;
    smb.Deinit(); // the contexts start afresh

    CSMBDirectory directory;
    CFileItemList items;
    ASSERT_TRUE(directory.GetDirectory(CURL{m_server}, items));
    for (const auto& item : items)
    {
      if (item->GetLabel().starts_with("many"))
        m_shares.push_back(item->GetPath());
    }
    if (m_shares.size() < 17)
      GTEST_SKIP() << "the server has " << m_shares.size() << " shares named many*, not 17";
  }

  void TearDown() override { smb.Deinit(); }

  static bool List(const std::string& share)
  {
    CSMBDirectory directory;
    CFileItemList items;
    return directory.GetDirectory(CURL{share}, items);
  }

  std::string m_server;
  std::vector<std::string> m_shares;
};

// Browsing mostly runs on one of a server's contexts, which keeps as many shares connected as when
// the server had one
TEST_F(TestSMBManyShares, BrowsingKeepsAsManySharesConnectedAsTheBudget)
{
  for (const std::string& share : m_shares)
    ASSERT_TRUE(List(share)) << CURL::GetRedacted(share);

  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

// A server's name and its address, and its URLs with and without 445, SMB's own port, share its
// contexts and its budget, as each reaches the same address and port
TEST_F(TestSMBManyShares, AServersNameAndItsAddressShareItsBudget)
{
  // Kodi registers a name cache, kodi-test doesn't
  struct CNameCache
  {
    CNameCache() : m_registered(!CServiceBroker::GetDNSNameCache())
    {
      if (m_registered)
        CServiceBroker::RegisterDNSNameCache(std::make_shared<CDNSNameCache>());
    }
    ~CNameCache()
    {
      if (m_registered)
        CServiceBroker::UnregisterDNSNameCache();
    }
    const bool m_registered;
  } names;

  const std::string address = CSMB::GetResolvedUrl(CURL{m_server}).GetHostName();
  const std::string alias = StringUtils::Format("kodi-test-{}-alias", getpid());
  CServiceBroker::GetDNSNameCache()->Add(alias, address);
  CURL aliased{m_server};
  aliased.SetHostName(alias);
  CURL withPort{m_server};
  if (!withPort.HasPort())
    withPort.SetPort(445);

  for (size_t share = 0; share < 16; ++share)
  {
    CURL url{m_shares[share]};
    if (share % 3 == 1)
      url.SetHostName(alias);
    else if (share % 3 == 2)
      url.SetPort(withPort.GetPort());
    ASSERT_TRUE(List(url.Get())) << CURL::GetRedacted(url.Get());
  }
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
  EXPECT_EQ(15u, smb.GetContexts(aliased));
  EXPECT_EQ(15u, smb.GetContexts(withPort));
  EXPECT_EQ(smb.GetContexts(CURL{m_server}), smb.GetContexts(aliased));
  EXPECT_EQ(smb.GetContexts(CURL{m_server}), smb.GetContexts(withPort));
}

// A server's share list goes on its first context, or one it has, in one checkout: lists asked for
// at once on a server without a context don't make others
TEST_F(TestSMBManyShares, ShareListsAtOnceGoOnOneContext)
{
  constexpr int THREADS = 8;
  for (int round = 0; round < 10; ++round)
  {
    smb.Deinit();
    std::atomic<int> ready{0};
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int thread = 0; thread < THREADS; ++thread)
    {
      threads.emplace_back(
          [this, &ready, &failures]
          {
            ++ready;
            while (ready < THREADS)
              std::this_thread::yield();
            if (!List(m_server))
              ++failures;
          });
    }
    for (auto& thread : threads)
      thread.join();
    EXPECT_EQ(0, failures);
    EXPECT_EQ(1u, smb.GetContexts(CURL{m_server})) << "round " << round;
  }
}

// Each call reserves the connection it makes, so contexts connecting at once keep the server to its
// budget between them, at any time
TEST_F(TestSMBManyShares, CallsAtOnceKeepTheServerToItsBudget)
{
  constexpr int THREADS = 8;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int thread = 0; thread < THREADS; ++thread)
  {
    threads.emplace_back(
        [this, thread, &failures]
        {
          for (size_t i = 0; i < m_shares.size(); ++i)
          {
            if (!List(m_shares[(i * 7 + thread * 3) % m_shares.size()]))
              ++failures;
          }
        });
  }
  for (auto& thread : threads)
    thread.join();

  EXPECT_EQ(0, failures);
  EXPECT_LE(smb.GetMostConnections(CURL{m_server}), 15u);
  EXPECT_LE(smb.GetContexts(CURL{m_server}), 15u);
}

// A connection that fails, as to a share the server hasn't, gives back the room it reserved
TEST_F(TestSMBManyShares, ConnectionsThatFailLeaveTheBudgetWhole)
{
  for (size_t share = 0; share < 15; ++share)
    ASSERT_TRUE(List(m_shares[share]));
  const std::string missing = URIUtils::AddFileToFolder(m_server, "kodi-test-no-such-share");
  for (int attempt = 0; attempt < 16; ++attempt)
    EXPECT_FALSE(List(missing));

  for (size_t share = 0; share < 15; ++share)
    ASSERT_TRUE(List(m_shares[share]));
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

// After a reset, a call that needs room evicts no connection of a retired context, which closes on
// a job: one that died in sleep would hold up the call for the client timeout. Where the server
// has no other context to evict from, the call connects over the budget at once.
TEST_F(TestSMBManyShares, ACallMakingRoomLeavesARetiredContextsConnectionsToItsClose)
{
  for (size_t share = 0; share < 15; ++share)
    ASSERT_TRUE(List(m_shares[share]));
  ASSERT_EQ(15u, smb.GetContexts(CURL{m_server}));
  {
    // a user keeps the context the reset retires from closing meanwhile
    const CSmbContextLease user = smb.GetContext(CURL{m_server});
    ASSERT_TRUE(user);
    smb.Reset();
    const auto start = std::chrono::steady_clock::now();
    ASSERT_TRUE(List(m_shares[15]));
    const auto elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_TRUE(user->IsRetired());
    EXPECT_EQ(1u, smb.GetContexts(CURL{m_server}));
    // well short of the wait for room, 3 s, as no other context could let a connection go
    EXPECT_LT(elapsed, std::chrono::seconds(2));
  }
  // the retired context closes as its user leaves
  EXPECT_EQ(1u, smb.GetContexts(CURL{m_server}));
}

// A file the many* shares have, for tests that hold connections in use. These need 18 many* shares,
// and KODI_TEST_SMB_ROOT too, naming a folder of a share that the many* shares export the folder of:
// the file is written there and opened in the same folder of each.
class TestSMBManySharesWithAFile : public TestSMBManyShares
{
protected:
  void SetUp() override
  {
    TestSMBManyShares::SetUp();
    if (IsSkipped() || HasFatalFailure())
      return;
    if (m_shares.size() < 18)
      GTEST_SKIP() << "the server has " << m_shares.size() << " shares named many*, not 18";
    const char* root = std::getenv("KODI_TEST_SMB_ROOT");
    if (!root)
      GTEST_SKIP() << "needs KODI_TEST_SMB_ROOT";
    m_root = root;
    // the folder KODI_TEST_SMB_ROOT names within its share
    const std::string path = CURL{m_root}.GetFileName();
    const size_t slash = path.find('/');
    m_within = slash == std::string::npos ? "" : path.substr(slash + 1);
    m_name = StringUtils::Format("kodi-test-{}-budget.bin", StringUtils::CreateUUID());
    CSMBFile writer;
    ASSERT_TRUE(writer.OpenForWrite(CURL{URIUtils::AddFileToFolder(m_root, m_name)}, true));
    m_written = true;
    ASSERT_EQ(4, writer.Write("kodi", 4));
    writer.Close();
    smb.Deinit();
  }

  void TearDown() override
  {
    m_files.clear();
    if (m_written)
      CSMBFile().Delete(CURL{URIUtils::AddFileToFolder(m_root, m_name)});
    TestSMBManyShares::TearDown();
  }

  bool Open(size_t share)
  {
    m_files.push_back(std::make_unique<CSMBFile>());
    const std::string folder = URIUtils::AddFileToFolder(m_shares[share], m_within);
    return m_files.back()->Open(CURL{URIUtils::AddFileToFolder(folder, m_name)});
  }

  std::string m_root;
  std::string m_within;
  std::string m_name;
  bool m_written{false};
  std::vector<std::unique_ptr<CSMBFile>> m_files;
};

// A context that connects while another keeps the server's budget of shares connected evicts one of
// those first, even where it has no connection of its own to let go
class TestSMBManySharesInUse : public TestSMBManySharesWithAFile
{
protected:
  void SetUp() override
  {
    TestSMBManySharesWithAFile::SetUp();
    if (IsSkipped() || HasFatalFailure())
      return;
    if (CSMB::MaxContextsPerServer() < 4)
      GTEST_SKIP() << "needs four contexts a server";

    // The first context keeps 15 shares connected, then one of them in use
    for (size_t share = 0; share < 15; ++share)
      ASSERT_TRUE(List(m_shares[share]));
    ASSERT_TRUE(Open(0));
    ASSERT_EQ(15u, smb.GetContexts(CURL{m_server}));
  }
};

// With parallel connections disabled
class TestSMBManySharesOnOneContext : public TestSMBManySharesWithAFile
{
protected:
  void SetUp() override
  {
    uint32_t& contexts =
        CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_smbMaxConnections;
    m_contexts = contexts;
    contexts = 1;
    TestSMBManySharesWithAFile::SetUp();
  }

  void TearDown() override
  {
    TestSMBManySharesWithAFile::TearDown();
    CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_smbMaxConnections = m_contexts;
  }

  uint32_t m_contexts{0};
};

// A call evicts an idle connection it doesn't use, however recently another call used it
TEST_F(TestSMBManySharesOnOneContext, ACallEvictsAnIdleConnectionItDoesntUse)
{
  // 14 connections in use, and the one used last idle
  for (size_t share = 0; share < 14; ++share)
    ASSERT_TRUE(Open(share));
  ASSERT_TRUE(List(m_shares[14]));

  ASSERT_TRUE(List(m_shares[15]));
  EXPECT_LE(smb.GetMostConnections(CURL{m_server}), 15u);
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

// A new share may temporarily exceed the cache budget while all sessions have open files.
TEST_F(TestSMBManySharesWithAFile, ACallConnectsOverTheBudgetAtOnceWhereEveryConnectionIsInUse)
{
  if (CSMB::MaxContextsPerServer() < 2)
    GTEST_SKIP() << "needs two contexts a server";
  // each holds its context, so the files are spread over the server's contexts
  for (size_t share = 0; share < 15; ++share)
    ASSERT_TRUE(Open(share));
  ASSERT_EQ(15u, smb.GetContexts(CURL{m_server}));

  const auto start = std::chrono::steady_clock::now();
  ASSERT_TRUE(List(m_shares[15]));
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(2));
  EXPECT_EQ(16u, smb.GetMostConnections(CURL{m_server}));
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

TEST_F(TestSMBManySharesInUse, ContextsConnectingMakeRoomFirst)
{
  // each of these goes on a context of its own, as every other has a user
  for (size_t share = 15; share < 18; ++share)
  {
    ASSERT_TRUE(Open(share));
    EXPECT_LE(smb.GetContexts(CURL{m_server}), 15u);
  }
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

TEST_F(TestSMBManySharesInUse, ShareEnumerationConsumesOneSlotInTheBudget)
{
  ASSERT_TRUE(List(m_server));
  EXPECT_EQ(15u, smb.GetContexts(CURL{m_server}));
}

// A server that takes fewer sessions than Kodi would make, where KODI_TEST_SMB_LIMITED_ROOT names a
// folder of a share that takes two at most (Samba's max connections = 2)
TEST(TestSMBLimitedServer, FilesOpenAtOnceShareTheSessionsTheServerTakes)
{
  const char* root = std::getenv("KODI_TEST_SMB_LIMITED_ROOT");
  if (!root)
    GTEST_SKIP() << "KODI_TEST_SMB_LIMITED_ROOT names no folder of a share of two sessions";
  // as many as each file would have a context of its own
  const unsigned int contexts =
      CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_smbMaxConnections;
  if (contexts < 3)
    GTEST_SKIP() << "the server's third context would never be asked for";
  smb.Deinit(); // the contexts start afresh

  const std::string path = URIUtils::AddFileToFolder(
      root, StringUtils::Format("kodi-test-{}-limited.bin", StringUtils::CreateUUID()));
  // removed however the test ends, once the files below are closed
  struct CRemove
  {
    ~CRemove() { CSMBFile().Delete(CURL{m_path}); }
    const std::string m_path;
  } const removal{path};
  {
    CSMBFile writer;
    ASSERT_TRUE(writer.OpenForWrite(CURL{path}, true));
    const std::string content(4096, 'k');
    ASSERT_EQ(static_cast<ssize_t>(content.size()), writer.Write(content.data(), content.size()));
  }
  {
    // each holds its context, so each next asks for another
    std::vector<std::unique_ptr<CSMBFile>> files;
    for (unsigned int i = 0; i < contexts; ++i)
    {
      files.push_back(std::make_unique<CSMBFile>());
      ASSERT_TRUE(files.back()->Open(CURL{path})) << "file " << i;
    }
    std::array<char, 100> buffer{};
    for (const auto& file : files)
      EXPECT_EQ(static_cast<ssize_t>(buffer.size()), file->Read(buffer.data(), buffer.size()));
  }

  // A context the server took for another share isn't one the limited share takes, an extra one or
  // the server's first: a file opened on it goes on one of the two sessions the share has. Where
  // KODI_TEST_SMB_ROOT is on the same server.
  if (const char* other = std::getenv("KODI_TEST_SMB_ROOT");
      other && CSMB::GetServerKey(CURL{other}) == CSMB::GetServerKey(CURL{path}))
  {
    {
      smb.Deinit();
      CSMBFile first;
      CSMBFile second;
      CSMBFile third;
      ASSERT_TRUE(first.Open(CURL{path}));
      ASSERT_TRUE(second.Open(CURL{path}));
      ASSERT_TRUE(CSMBDirectory().Exists(CURL{other}));
      ASSERT_EQ(3u, smb.GetContexts(CURL{path}));
      EXPECT_TRUE(third.Open(CURL{path}));
    }
    {
      smb.Deinit();
      ASSERT_TRUE(CSMBDirectory().Exists(CURL{other}));
      CSmbContextLease first = smb.GetContext(CURL{other});
      ASSERT_TRUE(first);
      CSMBFile second;
      CSMBFile third;
      CSMBFile fourth;
      ASSERT_TRUE(second.Open(CURL{path}));
      ASSERT_TRUE(third.Open(CURL{path}));
      ASSERT_EQ(3u, smb.GetContexts(CURL{path}));
      first.Reset();
      ASSERT_TRUE(fourth.Open(CURL{path}));
      std::array<char, 100> buffer{};
      EXPECT_EQ(static_cast<ssize_t>(buffer.size()), fourth.Read(buffer.data(), buffer.size()));
      // and the first still serves the other share
      EXPECT_EQ(3u, smb.GetContexts(CURL{path}));
    }
  }
  smb.Deinit();
}
