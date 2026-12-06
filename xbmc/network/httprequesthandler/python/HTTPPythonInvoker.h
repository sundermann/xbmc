/*
 *  Copyright (C) 2015-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/python/PythonInvoker.h"
#include "network/httprequesthandler/python/HTTPPythonRequest.h"

#include <memory>
#include <string>

class CHTTPPythonInvoker : public CPythonInvoker
{
public:
  ~CHTTPPythonInvoker() override;

protected:
  CHTTPPythonInvoker(XBPython* python, std::shared_ptr<HTTPPythonRequest> request);

  // overrides of CPythonInvoker
  void onAbort() override;
  void onError(const std::string& exceptionType = "", const std::string& exceptionValue = "", const std::string& exceptionTraceback = "") override;

  std::shared_ptr<HTTPPythonRequest> m_request;
  bool m_internalError = false;
};
