/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Bindings.h"
#include "interfaces/legacy/DrmCryptoSession.h"

using namespace XBMCAddon;
using namespace XBMCAddon::xbmcdrm;
using namespace KODI::PYTHON;

PYBIND11_MODULE(xbmcdrm, m, py::multiple_interpreters::per_interpreter_gil())
{
  InitializeModule(m);

  auto cryptoSession = Class<CryptoSession>(m, "CryptoSession");
  cryptoSession.def(py::init<const String&, const String&, const String&>(), py::arg("UUID"),
                    py::arg("cipherAlgorithm"), py::arg("macAlgorithm"), WITH_CONTEXT);
  ConstructInNew(cryptoSession);
  cryptoSession.def("GetKeyRequest", &CryptoSession::GetKeyRequest, py::arg("init"),
                    py::arg("mimeType"), py::arg("offlineKey"), py::arg("optionalParameters"),
                    WITH_CONTEXT);
  cryptoSession.def("GetPropertyString", &CryptoSession::GetPropertyString, py::arg("name"),
                    WITH_CONTEXT);
  cryptoSession.def("ProvideKeyResponse", &CryptoSession::ProvideKeyResponse, py::arg("response"),
                    WITH_CONTEXT);
  cryptoSession.def("RemoveKeys", &CryptoSession::RemoveKeys, WITH_CONTEXT);
  cryptoSession.def("RestoreKeys", &CryptoSession::RestoreKeys, py::arg("keySetId"), WITH_CONTEXT);
  cryptoSession.def("SetPropertyString", &CryptoSession::SetPropertyString, py::arg("name"),
                    py::arg("value"), WITH_CONTEXT);
  cryptoSession.def("Decrypt", &CryptoSession::Decrypt, py::arg("cipherKeyId"), py::arg("input"),
                    py::arg("iv"), WITH_CONTEXT);
  cryptoSession.def("Encrypt", &CryptoSession::Encrypt, py::arg("cipherKeyId"), py::arg("input"),
                    py::arg("iv"), WITH_CONTEXT);
  cryptoSession.def("Sign", &CryptoSession::Sign, py::arg("macKeyId"), py::arg("message"),
                    WITH_CONTEXT);
  cryptoSession.def("Verify", &CryptoSession::Verify, py::arg("macKeyId"), py::arg("message"),
                    py::arg("signature"), WITH_CONTEXT);
  FinishModule(m);
}
