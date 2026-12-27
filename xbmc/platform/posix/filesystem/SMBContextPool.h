/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "threads/Condition.h"
#include "threads/CriticalSection.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct smb2_context;
class CSmbContextPool;

struct SmbSession
{
  std::string share;
  std::string domain;
  std::string user;
  std::string password;
  int minProtocol{0};
  int maxProtocol{0};
  bool operator==(const SmbSession&) const = default;
};

//! One authenticated connection to one share. Hold its lock while using the client.
class CSmbContext : public CCriticalSection
{
public:
  explicit CSmbContext(std::string key);
  ~CSmbContext();
  CSmbContext(const CSmbContext&) = delete;
  CSmbContext& operator=(const CSmbContext&) = delete;

  struct Reply
  {
    static void Complete(smb2_context*, int status, void* data, void* opaque);
    bool done{false};
    int status{0};
    void* data{nullptr};
  };

  smb2_context* Get() const { return m_context; }
  bool Connect(int timeout);
  bool Wait(std::span<Reply> replies);
  bool Flush();
  bool HasPendingReads() const { return m_pendingReads != 0; }
  bool WaitForReadAhead() { return !HasPendingReads() || Wait({&m_readsDone, 1}); }
  void StartReadAhead()
  {
    ++m_pendingReads;
    m_readsDone.done = false;
  }
  void FinishReadAhead() { m_readsDone.done = --m_pendingReads == 0; }

  template<typename Function, typename... Args>
  Reply Call(Function function, Args... args)
  {
    Reply reply;
    if (!m_context)
      reply.status = -ENOTCONN;
    else if (const int result = function(m_context, args..., Reply::Complete, &reply); result < 0)
      reply.status = result;
    else if (!Wait({&reply, 1}))
      reply.status = -errno;
    if (reply.status < 0)
      errno = -reply.status;
    return reply;
  }

  //! The server it is for, as CSmbContextPool knows it
  const std::string& GetKey() const { return m_key; }
  //! Whether the pool has stopped handing it out
  bool IsRetired() const { return m_retired; }
  //! Whether this is an additional connection for the same share and credentials
  bool IsExtra() const { return m_extra; }

private:
  friend class CSmbContextPool;

  void Disconnect();
  const std::string m_key;
  SmbSession m_session;
  CSmbContextPool* m_pool{nullptr};
  smb2_context* m_context{nullptr};
  int m_timeout{0};
  size_t m_pendingReads{0};
  Reply m_readsDone{true};

  // guarded by the pool's lock
  unsigned int m_users = 0;
  std::chrono::steady_clock::time_point m_lastUsed;
  std::atomic<bool> m_retired{false};
  bool m_extra = false;
  //! An extra context is handed out only once its server has taken it
  bool m_confirmed = true;
};

/*!
 \brief One use of a context: by an open file for as long as it is open, else for a single call or
 listing. A context is not closed while it has users.
 */
class CSmbContextLease
{
public:
  CSmbContextLease() = default;
  CSmbContextLease(CSmbContextPool& pool, std::shared_ptr<CSmbContext> context);
  ~CSmbContextLease();
  CSmbContextLease(CSmbContextLease&& other) noexcept;
  CSmbContextLease& operator=(CSmbContextLease&& other) noexcept;
  CSmbContextLease(const CSmbContextLease&) = delete;
  CSmbContextLease& operator=(const CSmbContextLease&) = delete;

  void Reset();
  explicit operator bool() const { return m_context != nullptr; }
  CSmbContext& operator*() const { return *m_context; }
  CSmbContext* operator->() const { return m_context.get(); }

private:
  friend class CSmbContextPool;

  CSmbContextPool* m_pool = nullptr;
  std::shared_ptr<CSmbContext> m_context;
};

/*!
 \brief The contexts of each server and their users. Its lock is never held across a call on a
 context, nor while waiting for a context's lock.
 */
class CSmbContextPool
{
public:
  using Factory = std::function<std::shared_ptr<CSmbContext>()>;
  using TimePoint = std::chrono::steady_clock::time_point;

  //! How long a server's first context is kept once unused
  static constexpr std::chrono::seconds FIRST_CONTEXT_TIMEOUT{60};
  //! How long its other contexts are kept once unused
  static constexpr std::chrono::seconds OTHER_CONTEXT_TIMEOUT{30};
  //! How long a checkout waits for its server's last context to close, as the idle job closes it.
  //! A close that takes longer, as to a server that stalls, isn't waited for: the UI thread may be
  //! the one waiting, and a server that takes one session at a time may then refuse the new one, as
  //! it would any over its limit.
  static constexpr std::chrono::seconds CLOSE_WAIT{2};

  //! Reuse only matching sessions. A different share needs its own connection even
  //! when maxContexts already prevents additional connections for busy shares.
  CSmbContextLease Checkout(const std::string& key,
                            unsigned int maxContexts,
                            const Factory& create,
                            const SmbSession& session = {});

  //! \brief Stops handing a context out. It is closed once its last user releases it.
  void Retire(const CSmbContext& context);
  /*!
   \brief Retires every context. Those in use are closed as their last users release them.
   \param countClosing where true, each context handed back is counted as closing, as
   TakeOneUnused() counts one, until the caller reports it Closed(): meanwhile a checkout for a
   server left with no contexts waits for them, up to CLOSE_WAIT
   \return those without users, taken out as the others are retired, for the caller to close
   */
  std::vector<std::shared_ptr<CSmbContext>> RetireAll(bool countClosing = false);
  /*!
   \brief Retires the lease's context and lets go of the lease's use of it.
   \return the context, where that was its last use, for the caller to close, counted as closing
   until the caller reports it Closed(), as RetireAll(true) counts those it hands back; else empty,
   and the context is closed as its last user releases it
   */
  std::shared_ptr<CSmbContext> RetireAndRelease(CSmbContextLease lease);

  /*!
   \brief Retires a context its server wouldn't take, as a server does that limits its sessions,
   and gives the server no more contexts than it has left, until it has none. The caller holds a
   use of the context.
   */
  void Refused(const CSmbContext& context);

  //! \brief Lets an extra context, which its server has taken, go to other calls too
  void Confirm(CSmbContext& context);

  //! Share the least used confirmed connection for this session, if any.
  CSmbContextLease ShareConfirmed(const std::string& key, const SmbSession& session = {});

  //! \brief The contexts a server has
  size_t Count(const std::string& key) const;
  size_t Peak(const std::string& key) const;

  /*!
   \brief Takes out the contexts without users that were last used longer ago than their timeout,
   or every context without users if all, for the caller to close
   */
  std::vector<std::shared_ptr<CSmbContext>> TakeUnused(TimePoint now, bool all);
  /*!
   \brief Takes out one context TakeUnused(now, false) would take, if any, for the caller to close
   and then report Closed(). Until then, a checkout for its server, where the server has no other
   context, waits for it, up to CLOSE_WAIT: a server that takes one session at a time would refuse
   a new one while the old one logs off.
   */
  std::shared_ptr<CSmbContext> TakeOneUnused(TimePoint now);
  //! \brief A context of key's that TakeOneUnused() or RetireAll(true) took out has been closed
  void Closed(const std::string& key);
  //! \brief The checkouts waiting for a context to close, as tests wait for
  size_t WaitingForClose() const;

  /*!
   \brief Whether TakeUnused() would find a context to take. It doesn't wait for the pool's lock,
   which a checkout holds while it makes a context, and says no while that is held.
   */
  bool HasExpired(TimePoint now) const;

private:
  friend class CSmbContextLease;
  //! A lease lets go of its context, and of its reference to it under m_lock, so that a context
  //! taken for unused from then on, as by RetireAll(), is held by its taker alone
  void Release(std::shared_ptr<CSmbContext> lease);
  //! The confirmed context with the fewest users, the oldest of those with as few, if any
  static std::shared_ptr<CSmbContext> LeastUsedConfirmed(
      const std::vector<std::shared_ptr<CSmbContext>>& contexts, const SmbSession& session);

  mutable CCriticalSection m_lock;
  // server -> contexts, oldest first
  std::map<std::string, std::vector<std::shared_ptr<CSmbContext>>> m_contexts;
  std::map<std::string, size_t> m_peak;
  // server -> its contexts TakeOneUnused() or RetireAll(true) took out that aren't closed yet
  std::map<std::string, unsigned int> m_closing;
  size_t m_waitingForClose = 0;
  XbmcThreads::ConditionVariable m_closed;
  // server -> the most contexts it takes, where it refused one
  std::map<std::string, unsigned int> m_limits;
  std::vector<std::shared_ptr<CSmbContext>> m_retired; // until their last user leaves
};
