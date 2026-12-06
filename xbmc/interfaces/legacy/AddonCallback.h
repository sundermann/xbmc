/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "AddonClass.h"
#include "CallbackFunction.h"
#include "interfaces/python/InterpreterContext.h"

#include <cstdint>

namespace XBMCAddon
{

  /**
   * This class is the superclass for all API classes that are expected
   * to be able to handle cross-language polymorphism.
   */
  class AddonCallback : public AddonClass
  {
  protected:
    AddonCallback();

  public:
    ~AddonCallback() override;
    void invokeCallback(Callback* callback);
    uint64_t GetCallbackThread() const { return m_callbackThread; }

  private:
    const uint64_t m_callbackThread;
  };
}
