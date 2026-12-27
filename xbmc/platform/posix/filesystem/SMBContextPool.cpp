/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SMBContextPool.h"

#include "utils/log.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <mutex>
#include <utility>

#include <poll.h>

// clang-format off
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
// clang-format on

namespace
{
// Leave room for other sessions on Windows servers with a 20-session limit.
constexpr size_t MAX_CACHED_SESSIONS = 15;

#if LIBSMB2_MAJOR_VERSION < 7
// The 6.x public headers document the authentication modes but omit the enum.
constexpr int SMB2_SEC_NTLMSSP = 1;

// libsmb2 6.x adds and removes clients from a shared, unsynchronized list.
std::mutex contextMutex;
#endif

smb2_context* CreateContext()
{
#if LIBSMB2_MAJOR_VERSION < 7
  std::lock_guard lock(contextMutex);
#endif
  return smb2_init_context();
}

void DestroyContext(smb2_context* context)
{
#if LIBSMB2_MAJOR_VERSION < 7
  std::lock_guard lock(contextMutex);
#endif
  smb2_destroy_context(context);
}

int WaitForReplies(smb2_context* context, int timeout, std::span<CSmbContext::Reply> replies)
{
  const auto interval = std::chrono::seconds(timeout);
  auto deadline = std::chrono::steady_clock::now() + interval;
  while (!std::ranges::all_of(replies, &CSmbContext::Reply::done))
  {
    pollfd fd{smb2_get_fd(context), static_cast<short>(smb2_which_events(context)), 0};
    if (std::chrono::steady_clock::now() >= deadline)
      return ETIMEDOUT;
    if (poll(&fd, 1, 1000) < 0)
    {
      if (errno == EINTR)
        continue;
      return errno;
    }
    if ((fd.revents & POLLNVAL) || smb2_service(context, fd.revents) < 0)
      return replies.front().status < 0 ? -replies.front().status : ECONNRESET;
    // A single call such as opendir can fetch many pages before completing.
    if (fd.revents & POLLIN)
      deadline = std::chrono::steady_clock::now() + interval;
  }
  for (const auto& reply : replies)
  {
    if (reply.status == -ETIMEDOUT || reply.status == -ENETRESET)
      return -reply.status;
  }
  return 0;
}
} // namespace

CSmbContext::CSmbContext(std::string key)
  : m_key(std::move(key)),
    m_lastUsed(std::chrono::steady_clock::now())
{
}

CSmbContext::~CSmbContext()
{
  if (m_context)
    DestroyContext(m_context);
}

void CSmbContext::Reply::Complete(smb2_context* context, int status, void* data, void* opaque)
{
  if (status < 0)
  {
#ifdef LIBSMB2_NO_GET_NTERROR
    if (status == -nterror_to_errno(SMB2_STATUS_PATH_NOT_COVERED))
      status = -ENOTSUP;
    else if (status == -nterror_to_errno(SMB2_STATUS_INVALID_HANDLE))
      status = -ENETRESET;
#else
    const auto error = static_cast<uint32_t>(smb2_get_nterror(context));
    if (error == SMB2_STATUS_PATH_NOT_COVERED)
      status = -ENOTSUP;
    else if (error == SMB2_STATUS_USER_SESSION_DELETED ||
             error == SMB2_STATUS_NETWORK_NAME_DELETED || error == SMB2_STATUS_INVALID_HANDLE ||
             error == SMB2_STATUS_FILE_CLOSED)
      status = -ENETRESET;
#endif
  }
  *static_cast<Reply*>(opaque) = {true, status, data};
}

bool CSmbContext::Wait(std::span<Reply> replies)
{
  const int error = WaitForReplies(m_context, m_timeout, replies);
  if (!error)
    return true;

  Disconnect();
  errno = error;
  return false;
}

bool CSmbContext::Flush()
{
  // libsmb2 6.x queues requests until the next writable event.
  if (!(smb2_which_events(m_context) & POLLOUT) || smb2_service(m_context, POLLOUT) >= 0)
    return true;

  Disconnect();
  errno = ECONNRESET;
  return false;
}

void CSmbContext::Disconnect()
{
  // Destroying the client completes outstanding callbacks before their buffers leave scope.
  m_pool->Retire(*this);
  DestroyContext(std::exchange(m_context, nullptr));
}

bool CSmbContext::Connect(int timeout)
{
  std::unique_lock lock(*this);
  if (m_context)
  {
    // Notice a peer that closed an idle connection without adding a round trip on reuse.
    pollfd fd{smb2_get_fd(m_context), POLLIN, 0};
    if (fd.fd >= 0 && (poll(&fd, 1, 0) <= 0 ||
                       (!(fd.revents & POLLNVAL) && smb2_service(m_context, fd.revents) >= 0)))
      return true;

    Disconnect();
    errno = ENOTCONN;
    return false;
  }
  if (IsRetired())
  {
    errno = ENOTCONN;
    return false;
  }

  // Only time out while waiting. Read-ahead can sit unserviced while playback is paused.
  m_timeout = timeout;
  const int min = m_session.minProtocol;
  const int max = m_session.maxProtocol;
  if ((min == 3 && (max == 2 || max == 21)) || (min == 21 && max == 2))
  {
    errno = EINVAL;
    return false;
  }
  smb2_negotiate_version version = SMB2_VERSION_ANY;
  if (max == 2)
    version = SMB2_VERSION_0202;
  else if (max == 21)
    version = min == 21 ? SMB2_VERSION_0210 : SMB2_VERSION_ANY2;
  else if (min == 3 || min == 21)
    version = SMB2_VERSION_ANY3;

  std::string user = m_session.user;
  int error;
  for (;;)
  {
    m_context = CreateContext();
    if (!m_context)
    {
      errno = ENOMEM;
      return false;
    }
    smb2_set_version(m_context, version);
    smb2_set_authentication(m_context, SMB2_SEC_NTLMSSP);
    smb2_set_security_mode(m_context, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_user(m_context, user.c_str());
    smb2_set_domain(m_context, m_session.domain.c_str());
    // libsmb2 distinguishes anonymous access from a login with an empty password.
    smb2_set_password(m_context, user.empty() ? nullptr : m_session.password.c_str());

    Reply reply;
    const int result = smb2_connect_share_async(m_context, m_key.c_str(), m_session.share.c_str(),
                                                nullptr, Reply::Complete, &reply);
    error = result < 0 ? -result : WaitForReplies(m_context, timeout, {&reply, 1});
    if (!error && reply.status == 0)
      return true;
    if (!error)
      error = -reply.status;
    const auto dialect = smb2_get_dialect(m_context);
#ifdef LIBSMB2_NO_GET_NTERROR
    const bool negotiationRejected = error == nterror_to_errno(SMB2_STATUS_NOT_SUPPORTED);
    const bool accessDenied = error == EACCES;
    if (dialect != 0 && error == nterror_to_errno(SMB2_STATUS_LOGON_FAILURE))
      error = EACCES;
#else
    const auto status = static_cast<uint32_t>(smb2_get_nterror(m_context));
    const bool negotiationRejected = status == SMB2_STATUS_NOT_SUPPORTED;
    const bool accessDenied = status == SMB2_STATUS_ACCESS_DENIED;
    if (status == SMB2_STATUS_LOGON_FAILURE || status == SMB2_STATUS_WRONG_PASSWORD)
      error = EACCES;
#endif
    DestroyContext(std::exchange(m_context, nullptr));

    // libsmb2 has no 2.1-through-3.x selector. Retry only a rejected negotiation.
    if (min == 21 && version == SMB2_VERSION_ANY3 && dialect == 0 && negotiationRejected)
    {
      version = SMB2_VERSION_0210;
      continue;
    }
    // Windows can allow its Guest account while refusing anonymous access.
    if (user.empty() && m_session.password.empty() && dialect != 0 && error == EACCES)
    {
      user = "guest";
      continue;
    }
    // libsmb2 signs the 3.1.1 tree connect even when the server mapped the user to guest.
    if (accessDenied && dialect == SMB2_VERSION_0311 && version != SMB2_VERSION_0302)
    {
      version = SMB2_VERSION_0302;
      continue;
    }
#ifdef LIBSMB2_NO_GET_NTERROR
    CLog::Log(LOGDEBUG, LOGSAMBA, "SMB: Connecting to {} failed ({})", m_key, error);
#else
    CLog::Log(LOGDEBUG, LOGSAMBA, "SMB: Connecting to {} failed ({}, NT status {:#x})", m_key,
              error, status);
#endif
    break;
  }
  errno = error;
  return false;
}

CSmbContextLease::CSmbContextLease(CSmbContextPool& pool, std::shared_ptr<CSmbContext> context)
  : m_pool(&pool),
    m_context(std::move(context))
{
}

CSmbContextLease::~CSmbContextLease()
{
  Reset();
}

CSmbContextLease::CSmbContextLease(CSmbContextLease&& other) noexcept
  : m_pool(other.m_pool),
    m_context(std::move(other.m_context))
{
}

CSmbContextLease& CSmbContextLease::operator=(CSmbContextLease&& other) noexcept
{
  if (this != &other)
  {
    Reset();
    m_pool = other.m_pool;
    m_context = std::move(other.m_context);
  }
  return *this;
}

void CSmbContextLease::Reset()
{
  if (m_context)
    m_pool->Release(std::move(m_context));
}

CSmbContextLease CSmbContextPool::Checkout(const std::string& key,
                                           unsigned int maxContexts,
                                           const Factory& create,
                                           const SmbSession& session)
{
  std::shared_ptr<CSmbContext> evicted;
  std::unique_lock lock(m_lock);

  // A server that takes one session at a time would refuse a new one while its last context logs
  // off. The wait lets go of the pool's lock.
  if (!m_contexts.contains(key) && m_closing.contains(key))
  {
    ++m_waitingForClose;
    m_closed.wait(m_lock, CLOSE_WAIT, [this, &key] { return !m_closing.contains(key); });
    --m_waitingForClose;
  }

  auto& contexts = m_contexts[key];
  if (const auto limit = m_limits.find(key); limit != m_limits.end())
    maxContexts = std::min(maxContexts, limit->second);
  std::shared_ptr<CSmbContext> context;
  const auto active =
      std::ranges::count_if(contexts, [](const auto& candidate) { return candidate->m_users > 0; });
  const auto leastUsed = LeastUsedConfirmed(contexts, session);
  const auto matching = std::ranges::find(contexts, session, &CSmbContext::m_session);
  if (leastUsed && (leastUsed->m_users == 0 || active >= maxContexts))
  {
    context = leastUsed;
  }
  else if (matching == contexts.end() || active < maxContexts)
  {
    const bool extra = matching != contexts.end();
    context = create();
    if (context)
    {
      if (contexts.size() >= MAX_CACHED_SESSIONS)
      {
        auto oldest = contexts.end();
        for (auto it = contexts.begin(); it != contexts.end(); ++it)
        {
          if (!(*it)->m_users &&
              (oldest == contexts.end() || (*it)->m_lastUsed < (*oldest)->m_lastUsed))
            oldest = it;
        }
        if (oldest != contexts.end())
        {
          evicted = std::move(*oldest);
          contexts.erase(oldest);
        }
      }
      context->m_session = session;
      context->m_pool = this;
      context->m_extra = extra;
      context->m_confirmed = !context->m_extra;
      contexts.push_back(context);
      auto& peak = m_peak[key];
      peak = std::max(peak, contexts.size());
    }
    // where another can't be made, the server's own takes the call
    else if (leastUsed)
    {
      context = leastUsed;
    }
    else
    {
      if (contexts.empty())
        m_contexts.erase(key);
      return {};
    }
  }
  else
  {
    context = *matching;
  }

  context->m_users++;
  context->m_lastUsed = std::chrono::steady_clock::now();
  return CSmbContextLease(*this, std::move(context));
}

void CSmbContextPool::Release(std::shared_ptr<CSmbContext> lease)
{
  std::shared_ptr<CSmbContext> retired; // closed after m_lock is released
  std::unique_lock lock(m_lock);

  // The lease's reference goes now, under m_lock, never the last: a context with users is in
  // m_contexts or m_retired. A context taken for unused once it has none, as RetireAll(true) may
  // take it, then closes as its taker lets go of it, before the taker reports it closed (Closed()),
  // not as the lease would after.
  CSmbContext& context = *lease;
  lease.reset();
  // the time it is kept unused for runs from its last use
  context.m_lastUsed = std::chrono::steady_clock::now();
  if (--context.m_users > 0)
    return;
  if (!context.m_retired)
  {
    auto& contexts = m_contexts.at(context.m_key);
    if (contexts.size() > MAX_CACHED_SESSIONS)
    {
      auto it = std::ranges::find(contexts, &context, &std::shared_ptr<CSmbContext>::get);
      context.m_retired = true;
      retired = std::move(*it);
      contexts.erase(it);
    }
    return;
  }

  const auto it = std::ranges::find_if(m_retired, [&context](const auto& retiredContext)
                                       { return retiredContext.get() == &context; });
  if (it != m_retired.end())
  {
    retired = std::move(*it);
    m_retired.erase(it);
  }
}

void CSmbContextPool::Retire(const CSmbContext& context)
{
  std::shared_ptr<CSmbContext> unused; // closed after m_lock is released
  std::unique_lock lock(m_lock);

  const auto entry = m_contexts.find(context.m_key);
  if (entry == m_contexts.end())
    return;

  auto& contexts = entry->second;
  const auto it = std::ranges::find_if(contexts, [&context](const auto& candidate)
                                       { return candidate.get() == &context; });
  if (it == contexts.end())
    return; // already retired

  (*it)->m_retired = true;
  if (context.m_users > 0)
    m_retired.push_back(std::move(*it));
  else
    unused = std::move(*it);
  contexts.erase(it);
  if (contexts.empty())
  {
    m_peak.erase(entry->first);
    m_limits.erase(entry->first);
    m_contexts.erase(entry);
  }
}

void CSmbContextPool::Refused(const CSmbContext& context)
{
  std::unique_lock lock(m_lock);
  const auto entry = m_contexts.find(context.m_key);
  if (entry == m_contexts.end())
    return;
  // One retired meanwhile, as by RetireAll(), says nothing of the contexts its server has now
  if (std::ranges::find_if(entry->second, [&context](const auto& candidate)
                           { return candidate.get() == &context; }) == entry->second.end())
    return;
  const auto others = std::ranges::count_if(entry->second, [&context](const auto& candidate)
                                            { return candidate.get() != &context; });

  // The lock is recursive, and the caller's use keeps the context from being closed in there
  Retire(context);
  if (others > 0)
    m_limits[context.m_key] = static_cast<unsigned int>(others);
}

void CSmbContextPool::Confirm(CSmbContext& context)
{
  std::unique_lock lock(m_lock);
  context.m_confirmed = true;
}

CSmbContextLease CSmbContextPool::ShareConfirmed(const std::string& key, const SmbSession& session)
{
  std::unique_lock lock(m_lock);
  const auto entry = m_contexts.find(key);
  if (entry == m_contexts.end())
    return {};
  auto context = LeastUsedConfirmed(entry->second, session);
  if (!context)
    return {};
  context->m_users++;
  context->m_lastUsed = std::chrono::steady_clock::now();
  return CSmbContextLease(*this, std::move(context));
}

size_t CSmbContextPool::Peak(const std::string& key) const
{
  std::unique_lock lock(m_lock);
  const auto it = m_peak.find(key);
  return it == m_peak.end() ? 0 : it->second;
}

size_t CSmbContextPool::Count(const std::string& key) const
{
  std::unique_lock lock(m_lock);
  const auto entry = m_contexts.find(key);
  return entry == m_contexts.end() ? 0 : entry->second.size();
}

std::shared_ptr<CSmbContext> CSmbContextPool::LeastUsedConfirmed(
    const std::vector<std::shared_ptr<CSmbContext>>& contexts, const SmbSession& session)
{
  std::shared_ptr<CSmbContext> leastUsed;
  for (const auto& candidate : contexts)
  {
    if (candidate->m_confirmed && candidate->m_session == session &&
        (!leastUsed || candidate->m_users < leastUsed->m_users))
      leastUsed = candidate;
  }
  return leastUsed;
}

std::vector<std::shared_ptr<CSmbContext>> CSmbContextPool::RetireAll(bool countClosing)
{
  // closed by the caller, after m_lock is released
  std::vector<std::shared_ptr<CSmbContext>> unused;
  decltype(m_contexts) contexts;
  std::unique_lock lock(m_lock);
  contexts.swap(m_contexts);
  m_peak.clear();
  m_limits.clear();

  for (auto& entry : contexts)
  {
    for (auto& context : entry.second)
    {
      context->m_retired = true;
      if (context->m_users > 0)
      {
        m_retired.push_back(std::move(context));
      }
      else
      {
        if (countClosing)
          ++m_closing[entry.first];
        unused.push_back(std::move(context));
      }
    }
  }
  return unused;
}

std::shared_ptr<CSmbContext> CSmbContextPool::RetireAndRelease(CSmbContextLease lease)
{
  std::unique_lock lock(m_lock);
  std::shared_ptr<CSmbContext> context = std::move(lease.m_context);
  if (!context)
    return {};

  // The lock is recursive, and the lease's use keeps the context from being closed in there
  Retire(*context);
  if (--context->m_users > 0)
  {
    // closed as its last user releases it, from m_retired: this reference goes under m_lock, as a
    // lease's does (Release())
    context.reset();
    return {};
  }
  std::erase(m_retired, context);
  ++m_closing[context->GetKey()];
  return context;
}

bool CSmbContextPool::HasExpired(TimePoint now) const
{
  std::unique_lock lock(m_lock, std::try_to_lock);
  if (!lock.owns_lock())
    return false;

  for (const auto& entry : m_contexts)
  {
    const auto& contexts = entry.second;
    for (auto it = contexts.begin(); it != contexts.end(); ++it)
    {
      const auto timeout = it == contexts.begin() ? FIRST_CONTEXT_TIMEOUT : OTHER_CONTEXT_TIMEOUT;
      if ((*it)->m_users == 0 && now - (*it)->m_lastUsed > timeout)
        return true;
    }
  }
  return false;
}

void CSmbContextPool::Closed(const std::string& key)
{
  {
    std::unique_lock lock(m_lock);
    const auto closing = m_closing.find(key);
    if (closing != m_closing.end() && --closing->second == 0)
      m_closing.erase(closing);
  }
  m_closed.notifyAll();
}

size_t CSmbContextPool::WaitingForClose() const
{
  std::unique_lock lock(m_lock);
  return m_waitingForClose;
}

std::shared_ptr<CSmbContext> CSmbContextPool::TakeOneUnused(TimePoint now)
{
  std::unique_lock lock(m_lock);

  for (auto entry = m_contexts.begin(); entry != m_contexts.end(); ++entry)
  {
    auto& contexts = entry->second;
    for (auto it = contexts.begin(); it != contexts.end(); ++it)
    {
      const auto timeout = it == contexts.begin() ? FIRST_CONTEXT_TIMEOUT : OTHER_CONTEXT_TIMEOUT;
      if ((*it)->m_users == 0 && now - (*it)->m_lastUsed > timeout)
      {
        std::shared_ptr<CSmbContext> unused = std::move(*it);
        unused->m_retired = true;
        ++m_closing[entry->first];
        contexts.erase(it);
        if (contexts.empty())
        {
          m_peak.erase(entry->first);
          m_limits.erase(entry->first);
          m_contexts.erase(entry);
        }
        return unused;
      }
    }
  }
  return {};
}

std::vector<std::shared_ptr<CSmbContext>> CSmbContextPool::TakeUnused(TimePoint now, bool all)
{
  std::vector<std::shared_ptr<CSmbContext>> unused;
  std::unique_lock lock(m_lock);

  for (auto entry = m_contexts.begin(); entry != m_contexts.end();)
  {
    auto& contexts = entry->second;
    for (auto it = contexts.begin(); it != contexts.end();)
    {
      const auto timeout = it == contexts.begin() ? FIRST_CONTEXT_TIMEOUT : OTHER_CONTEXT_TIMEOUT;
      if ((*it)->m_users == 0 && (all || now - (*it)->m_lastUsed > timeout))
      {
        (*it)->m_retired = true;
        unused.push_back(std::move(*it));
        it = contexts.erase(it);
      }
      else
        ++it;
    }

    if (contexts.empty())
    {
      m_peak.erase(entry->first);
      m_limits.erase(entry->first);
      entry = m_contexts.erase(entry);
    }
    else
      ++entry;
  }
  return unused;
}
