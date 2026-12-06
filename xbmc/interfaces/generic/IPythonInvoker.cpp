/*
 *  Copyright (C) 2015-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "IPythonInvoker.h"

#include <string>
#include <vector>

bool IPythonInvoker::Execute(const std::string& script, const std::vector<std::string>& arguments)
{
  return execute(script, arguments);
}

bool IPythonInvoker::Stop(bool abort)
{
  return stop(abort);
}

bool IPythonInvoker::IsActive() const
{
  return GetState() > InvokerStateUninitialized && GetState() < InvokerStateScriptDone;
}

bool IPythonInvoker::IsRunning() const
{
  return GetState() == InvokerStateRunning;
}

bool IPythonInvoker::IsStopping() const
{
  return GetState() == InvokerStateStopping;
}

void IPythonInvoker::setState(InvokerState state)
{
  // Only ever forward, though the thread stopping a script can set its state as the script ends
  InvokerState previous{m_state.load()};
  while (state > previous && !m_state.compare_exchange_weak(previous, state))
  {
  }
}
