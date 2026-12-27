/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

// SMBFile.h: interface for the CSMBFile class.

//

//////////////////////////////////////////////////////////////////////

#include "SMBContextPool.h"
#include "URL.h"
#include "filesystem/IFile.h"
#include "threads/CriticalSection.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct smb2fh;
struct smb2_stat_64;

class CSMB
{
public:
  ~CSMB();
  void Deinit();
  void Reset();
  void Abandon(CSmbContextLease context);
  void CheckIfIdle();

  CSmbContextLease GetContext(const CURL& url);
  static std::string GetServerKey(const CURL& url);
  static bool IsConnectionError(int error);
  static unsigned int MaxContextsPerServer();
  size_t GetContexts(const CURL& url);
  size_t GetMostConnections(const CURL& url);
  static std::string Path(const CURL& url);
  static bool IsDirectory(CSmbContext& context,
                          const smb2_stat_64& info,
                          const std::string& path,
                          const char* entry = nullptr);
  static CURL GetResolvedUrl(const CURL& url);
  static CURL GetAuthenticatedUrl(const CURL& url);

private:
  class CMaintenanceJob;
  void CloseIdleContexts();
  void CloseRetired(std::vector<std::shared_ptr<CSmbContext>> contexts);
  void CloseRetiredOnJob(std::vector<std::shared_ptr<CSmbContext>> contexts);

  CSmbContextPool m_pool;
  std::atomic<bool> m_maintenancePending{false};
};

extern CSMB smb;

namespace XFILE
{
namespace SMBFileRecovery
{
class ISMBFileOperations
{
public:
  virtual ~ISMBFileOperations() = default;

  //! A use of a context of url's server, for a call, or for as long as a file is open on it
  virtual CSmbContextLease GetContext(const CURL& url) = 0;
  virtual CURL Resolve(const CURL& url) = 0;

  // Calls on a context, which take its lock. A file is used on the context it was opened on.
  virtual smb2fh* Open(CSmbContext& context, const CURL& url, int flags) = 0;
  virtual int Truncate(CSmbContext& context, smb2fh* file, int64_t size) = 0;
  virtual int Close(CSmbContext& context, smb2fh* file) = 0;
  virtual ssize_t Read(CSmbContext& context, smb2fh* file, void* buffer, size_t size) = 0;
  virtual ssize_t Write(CSmbContext& context, smb2fh* file, const void* buffer, size_t size) = 0;
  virtual int64_t Seek(CSmbContext& context, smb2fh* file, int64_t offset, int whence) = 0;
  virtual int Stat(CSmbContext& context, const std::string& path, struct stat* buffer) = 0;
  virtual int FStat(CSmbContext& context, smb2fh* file, struct stat* buffer) = 0;
  virtual int Unlink(CSmbContext& context, const std::string& path) = 0;
  virtual int Rename(CSmbContext& context, const std::string& from, const std::string& to) = 0;

  //! Retire a failed connection without waiting for a close on the network.
  virtual void Abandon(CSmbContextLease context, smb2fh* file) = 0;
  //! How long a file left so is reopened again while its server doesn't answer
  virtual std::chrono::milliseconds AnswerWait() = 0;
};

constexpr bool IsReconnectableReadError(int error) noexcept
{
  switch (error)
  {
#ifdef ENETRESET
    case ENETRESET:
#endif
    case ECONNRESET:
    case ECONNABORTED:
    case ENOTCONN:
    case EPIPE:
    case ETIMEDOUT:
      return true;
    default:
      return false;
  }
}

constexpr bool IsValidEof(int64_t offset, int64_t fileSize) noexcept
{
  return offset >= fileSize;
}
} // namespace SMBFileRecovery

class CSMBFile : public IFile
{
public:
  CSMBFile();
  ~CSMBFile() override;
  void Close() override;
  int64_t Seek(int64_t iFilePosition, int iWhence = SEEK_SET) override;
  ssize_t Read(void* lpBuf, size_t uiBufSize) override;
  bool Open(const CURL& url) override;
  bool Exists(const CURL& url) override;
  int Stat(const CURL& url, struct __stat64* buffer) override;
  int Stat(struct __stat64* buffer) override;
  int Truncate(int64_t size) override;
  int64_t GetLength() override;
  int64_t GetPosition() override;
  ssize_t Write(const void* lpBuf, size_t uiBufSize) override;

  bool OpenForWrite(const CURL& url, bool bOverWrite = false) override;
  bool Delete(const CURL& url) override;
  bool Rename(const CURL& url, const CURL& urlnew) override;
  int GetChunkSize() override;
  int IoControl(IOControl request, void* param) override;

protected:
  explicit CSMBFile(SMBFileRecovery::ISMBFileOperations& fileOperations);
  CURL m_url;
  bool IsValidFile(const std::string& strFileName);
  int64_t m_fileSize;
  smb2fh* m_file{nullptr};
  bool m_allowRetry{true};

private:
  bool CanAttemptRecoveryLocked();
  bool BeginRecoveryAttemptLocked();
  void ResetRecoveryStateLocked();
  //! Lets go of the file's context once it can't be read any more, as after a recovery that failed.
  //! Takes lock, held by the caller, again where it was let go of.
  void ReleaseContextIfDone(std::unique_lock<CCriticalSection>& lock);
  bool ReopenAtPositionLocked(int64_t offset,
                              int whence,
                              const CURL& reopenPath,
                              int64_t& resolvedPosition);
  //! Lets go of file, which failed with error, and was taken off the file. Where error is no answer
  //! (CSMB::IsConnectionError()), it is left to its context to close (Abandon()), with the context.
  void LetGoOfFailedFileLocked(smb2fh* file, int error);
  //! Whether a reopen that failed with error is tried again
  bool MayRetryReopenLocked(int error) const;
  //! Whether a reopen that failed with error is tried again, attempts spent or not, as until
  //! m_answerDeadline after the file was left to its context: where it got no answer, or one worth
  //! a reconnect, as a tunnel or forward that takes the connection gives while it can't reach the
  //! server
  bool AwaitingAnswerLocked(int error) const;
  //! The wait before the next attempt to reopen
  std::chrono::milliseconds RecoveryBackoffLocked() const;

  std::unique_ptr<SMBFileRecovery::ISMBFileOperations> m_defaultFileOperations;
  SMBFileRecovery::ISMBFileOperations& m_fileOperations;
  //! Guards the file's state. Taken before a context's lock, never after it.
  CCriticalSection m_lock;
  //! The context m_file is open on, kept while a reopen is due
  CSmbContextLease m_context;
  bool m_reopenEnabled{false};
  bool m_reopenOnNextRead{false};
  int64_t m_readPosition{0};
  uint64_t m_positionGeneration{0};
  uint64_t m_reopenInProgressGeneration{0};
  unsigned int m_recoveryAttempts{0};
  int m_lastRecoveryError{0};
  //! Until when a reopen that gets no answer is tried again, set as a file is first left to its
  //! context in a recovery: the server may answer once the network is back, as after the device woke
  std::chrono::steady_clock::time_point m_answerDeadline{};
};
}
