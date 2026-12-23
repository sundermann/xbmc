/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SMBDirectory.h"

#include "FileItem.h"
#include "FileItemList.h"
#include "ServiceBroker.h"
#include "filesystem/PlatformFileSystem.h"
#include "network/DNSNameCache.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/URIUtils.h"
#include "utils/XTimeUtils.h"
#include "utils/log.h"

#include "platform/posix/filesystem/SMBWSDiscovery.h"
#include "platform/posix/filesystem/SMBZeroconfServers.h"

#if defined(HAS_ZEROCONF)
#include "interfaces/AnnouncementManager.h"
#include "jobs/JobManager.h"
#include "network/ZeroconfBrowser.h"
#endif

#include <cerrno>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fmt/format.h>

// clang-format off
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
#ifdef LIBSMB2_SRVSVC_V2
#include <smb2/libsmb2-share-enum.h>
#else
#include <smb2/libsmb2-dcerpc-srvsvc.h>
#endif
// clang-format on

using namespace XFILE;

namespace
{

constexpr int WERR_ACCESS_DENIED = 5;

#ifndef LIBSMB2_SRVSVC_V2
constexpr auto SMB2_SHARE_INFO_1 = SHARE_INFO_1;
constexpr auto SMB2_SHARE_TYPE_DISKTREE = SHARE_TYPE_DISKTREE;
constexpr auto SMB2_SHARE_TYPE_HIDDEN = SHARE_TYPE_HIDDEN;
#endif

KODI::TIME::FileTime GetDirEntryTime(const smb2_stat_64& st)
{
  const auto timeDate = st.smb2_mtime ? st.smb2_mtime : st.smb2_btime;
  KODI::TIME::FileTime fileTime{};
  KODI::TIME::FileTime localTime{};
  KODI::TIME::TimeTToFileTime(timeDate, &fileTime);
  KODI::TIME::FileTimeToLocalFileTime(&fileTime, &localTime);

  return localTime;
}

bool CanDiscoverServers()
{
  if (const auto settingsComponent = CServiceBroker::GetSettingsComponent(); settingsComponent)
    if (const auto settings = settingsComponent->GetSettings(); settings)
      // Check WS-Discovery daemon enabled, if not return as smb:// cant be handled further
      return settings->GetBool(CSettings::SETTING_SERVICES_WSDISCOVERY);

  return false;
}

#if defined(HAS_ZEROCONF)
constexpr std::string_view SMB_SERVICE_TYPE = "_smb._tcp.";

//! Get the SMB services announced over mDNS/DNS-SD
std::vector<SMBZeroconfService> FindZeroconfServices()
{
  CZeroconfBrowser& browser = *CZeroconfBrowser::GetInstance();
  // Started with the network services, this only matters if it was stopped since
  browser.Start();

  std::vector<SMBZeroconfService> services;
  for (const auto& service : browser.GetFoundServices())
  {
    if (service.GetType() == SMB_SERVICE_TYPE)
      services.push_back({service.GetName(), service.GetDomain()});
  }
  return services;
}

//! Resolve an SMB service, up to a timeout
std::optional<SMBZeroconfServer> ResolveZeroconfService(const SMBZeroconfService& smbService)
{
  CZeroconfBrowser::ZeroconfService service(smbService.name, std::string(SMB_SERVICE_TYPE),
                                            smbService.domain);
  if (!CZeroconfBrowser::GetInstance()->ResolveService(service))
  {
    CLog::LogF(LOGDEBUG, "Could not resolve SMB server '{}'", smbService.name);
    return std::nullopt;
  }
  return SMBZeroconfServer{service.GetName(), service.GetIP(), service.GetPort()};
}

CSMBZeroconfServers& GetZeroconfServers()
{
  static CSMBZeroconfServers servers(
      FindZeroconfServices, ResolveZeroconfService,
      [](std::function<void()> work)
      {
        if (const auto jobManager = CServiceBroker::GetJobManager(); jobManager)
          jobManager->Submit(std::move(work));
      },
      []
      {
        // Refreshes smb:// if it is open
        if (const auto announcer = CServiceBroker::GetAnnouncementManager(); announcer)
          announcer->Announce(
              ANNOUNCEMENT::SourcesEvent{ANNOUNCEMENT::EVENT::SOURCES::Updated{"smb://"}});
      });
  // From the first listing on, services found or lost later update it, also while it is open
  [[maybe_unused]] static const bool watching = []
  {
    CZeroconfBrowser::GetInstance()->SetServicesChangedCallback(
        [] { GetZeroconfServers().Refresh(); });
    return true;
  }();
  return servers;
}

/*!
 * \brief Add the SMB servers announced over mDNS/DNS-SD that are not listed yet.
 *
 * Samba with Avahi, macOS and most NAS announce _smb._tcp, but only answer WS-Discovery
 * if that is installed or enabled separately. They are resolved in the background, so this
 * adds the servers resolved so far.
 */
void AddZeroconfServers(CFileItemList& items)
{
  // The endpoints WS-Discovery listed
  std::set<SMBEndpoint> listed;
  const auto dnsCache = CServiceBroker::GetDNSNameCache();
  for (const auto& item : items)
  {
    const CURL url(item->GetPath());
    const std::string& host = url.GetHostName();
    std::string address;
    // A computer is listed by the address WS-Discovery found it at, even if the DNS cache has
    // another one for its name
    const bool computer =
        WSDiscovery::CWSDiscoveryPosix::IsInitialized() &&
        dynamic_cast<WSDiscovery::CWSDiscoveryPosix&>(CServiceBroker::GetWSDiscovery())
            .GetCached(host, address);
    if (!computer && !(dnsCache && dnsCache->GetCached(host, address)))
      address.clear();
    AddListedHost(listed, host, url.HasPort() ? url.GetPort() : SMB_DEFAULT_PORT, computer,
                  address);
  }

  for (const auto& server : SelectNewSMBServers(listed, GetZeroconfServers().GetServers()))
  {
    CURL serverUrl;
    serverUrl.SetProtocol("smb");
    serverUrl.SetHostName(server.ip);
    if (server.port != SMB_DEFAULT_PORT)
      serverUrl.SetPort(server.port);

    const auto item = std::make_shared<CFileItem>(serverUrl.Get(), server.name);
    item->SetFolder(true);
    items.Add(item);
  }
}
#endif

} // Unnamed namespace

CSMBDirectory::CSMBDirectory(void) = default;

CSMBDirectory::~CSMBDirectory(void) = default;

bool CSMBDirectory::GetDirectory(const CURL& url, CFileItemList& items)
{
  // We accept smb://[[[domain;]user[:password@]]server[/share[/path[/file]]]]

  // if url provided does not having anything except smb protocol, list the smb servers
  // found with WS-Discovery and mDNS to mimic smbv1 behaviour
  std::string strRoot = url.Get();
  if (strRoot == "smb://")
  {
    bool listed = false;
    if (CanDiscoverServers())
    {
      WSDiscovery::CWSDiscoveryPosix& WSInstance =
          dynamic_cast<WSDiscovery::CWSDiscoveryPosix&>(CServiceBroker::GetWSDiscovery());
      listed = WSInstance.GetServerList(items);
    }

#if defined(HAS_ZEROCONF)
    AddZeroconfServers(items);
    listed = true;
#endif

    return listed;
  }

  CURL auth = CSMB::GetAuthenticatedUrl(url);
  const auto context = smb.GetContext(auth);
  if (!context)
    return ReportError(url, errno);

  std::unique_lock lock(*context);
  if (url.GetShareName().empty())
  {
    const auto reply = context->Call(smb2_share_enum_async, SMB2_SHARE_INFO_1);
    if (reply.status != 0 || !reply.data)
    {
      if (reply.data && context->Get())
        smb2_free_data(context->Get(), reply.data);
      const int error = reply.status < 0 ? -reply.status : EIO;
      return ReportError(url, reply.status == WERR_ACCESS_DENIED ? EACCES : error);
    }
    const auto addShare = [&](const char* netname, uint32_t type)
    {
      if (!netname || (type & 3) != SMB2_SHARE_TYPE_DISKTREE || (type & SMB2_SHARE_TYPE_HIDDEN))
        return;

      const std::string name = netname;
      if (name.empty() || name.back() == '$')
        return;
      std::string path = URIUtils::AddFileToFolder(strRoot, name);
      URIUtils::AddSlashAtEnd(path);
      auto item = std::make_shared<CFileItem>(path, name);
      item->SetFolder(true);
      items.Add(item);
    };
#ifdef LIBSMB2_SRVSVC_V2
    const auto* shares = static_cast<smb2_share_enum_reply*>(reply.data);
    for (uint32_t i = 0; i < shares->entries_read; ++i)
    {
      const auto& share = shares->share_info.info_1[i];
      addShare(share.netname, share.type);
    }
#else
    const auto& shares = static_cast<srvsvc_NetrShareEnum_rep*>(reply.data)->ses.ShareInfo.Level1;
    for (uint32_t i = 0; i < shares.EntriesRead; ++i)
    {
      const auto& share = shares.Buffer->share_info_1[i];
      addShare(share.netname.utf8, share.type);
    }
#endif
    smb2_free_data(context->Get(), reply.data);
    return true;
  }

  const auto directory = CSMB::Path(url);
  const auto reply = context->Call(smb2_opendir_async, directory.c_str());
  if (reply.status < 0)
    return ReportError(url, -reply.status);

  auto* dir = static_cast<smb2dir*>(reply.data);
  std::vector<CFileItemPtr> fileItems;
  URIUtils::AddSlashAtEnd(strRoot);
  while (const auto* entry = smb2_readdir(context->Get(), dir))
  {
    const std::string name = entry->name;
    if (name == "." || name == ".." || name == "lost+found")
      continue;

    const auto& st = entry->st;
    const bool isDir = CSMB::IsDirectory(*context, st, directory, entry->name);
    if (!context->Get())
      return false;
    std::string path = strRoot + name;
    if (isDir)
      URIUtils::AddSlashAtEnd(path);

    const auto& item = fileItems.emplace_back(std::make_shared<CFileItem>(path, name));
    item->SetDateTime(GetDirEntryTime(st));
    item->SetFolder(isDir);
    if (!isDir)
      item->SetSize(st.smb2_size);
    item->SetProperty(DIR_PROPERTY_STAT_MTIME, static_cast<int64_t>(st.smb2_mtime));
    item->SetProperty(DIR_PROPERTY_STAT_CTIME, static_cast<int64_t>(st.smb2_ctime));
    bool hidden = name.starts_with('.');
#if LIBSMB2_MAJOR_VERSION >= 7
    hidden |= (st.smb2_attributes & SMB2_FILE_ATTRIBUTE_HIDDEN) != 0;
#endif
    if (hidden)
      item->SetProperty("file:hidden", true);
  }
  smb2_closedir(context->Get(), dir);
  items.AddItems(std::move(fileItems));
  return true;
}

bool CSMBDirectory::ReportError(const CURL& url, int error)
{
  CLog::LogF(LOGERROR, "Unable to open '{}': {}", url.GetRedacted(), strerror(error));
  if (m_flags & DIR_FLAG_ALLOW_PROMPT)
  {
    if (error == EACCES || error == EPERM)
      RequireAuthentication(url);
    else if (error == ENODEV || error == ENOENT)
      SetErrorDialog(
          257,
          fmt::format(
              fmt::runtime(CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(770)),
              error));
    else
      SetErrorDialog(257, strerror(error));
  }
  return false;
}

bool CSMBDirectory::Create(const CURL& url)
{
  const auto context = smb.GetContext(CSMB::GetAuthenticatedUrl(url));
  if (!context)
    return false;
  std::unique_lock lock(*context);
  const auto result = context->Call(smb2_mkdir_async, CSMB::Path(url).c_str());
  return result.status == 0 || result.status == -EEXIST;
}

bool CSMBDirectory::Remove(const CURL& url)
{
  const auto context = smb.GetContext(CSMB::GetAuthenticatedUrl(url));
  if (!context)
    return false;
  std::unique_lock lock(*context);
  const auto result = context->Call(smb2_rmdir_async, CSMB::Path(url).c_str());
  return result.status == 0 || result.status == -ENOENT;
}

bool CSMBDirectory::Exists(const CURL& url)
{
  if (url.GetHostName().empty())
    return false;
  if (url.GetShareName().empty())
  {
    CFileItemList shares;
    return GetDirectory(url, shares);
  }
  const auto context = smb.GetContext(CSMB::GetAuthenticatedUrl(url));
  if (!context)
    return false;
  std::unique_lock lock(*context);
  smb2_stat_64 info{};
  const auto path = CSMB::Path(url);
  return context->Call(smb2_stat_async, path.c_str(), &info).status == 0 &&
         CSMB::IsDirectory(*context, info, path);
}

IDirectory* XFILE::CreateSMBDirectory()
{
  return new CSMBDirectory();
}
