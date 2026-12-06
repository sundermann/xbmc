/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */
#include "AddonCallback.h"

#include "interfaces/python/InterpreterContext.h"

namespace XBMCAddon
{
AddonCallback::AddonCallback()
  : m_callbackThread(languageHook ? InterpreterContext::CurrentThreadId() : 0)
{
}

  // need a place to put the vtab
  AddonCallback::~AddonCallback() = default;

  void AddonCallback::invokeCallback(Callback* callback)
  {
    if (callback)
    {
      if (languageHook)
        languageHook->QueueCallback(callback, m_callbackThread);
      else
        AddonClass::Ref<Callback>(callback)->executeCallback();
    }
  }
}

