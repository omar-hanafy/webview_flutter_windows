// Based on ANGLE's RoHelper (CompositorNativeWindow11.{cpp,h})
// - https://github.com/google/angle/blob/main/src/libANGLE/renderer/d3d/d3d11/converged/CompositorNativeWindow11.h
// - https://github.com/google/angle/blob/main/src/libANGLE/renderer/d3d/d3d11/converged/CompositorNativeWindow11.cpp
// - https://gist.github.com/clarkezone/43e984fb9bdcd2cfcd9a4f41c208a02f 
//
// Copyright 2018 The ANGLE Project Authors.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions
// are met:
//
//     Redistributions of source code must retain the above copyright
//     notice, this list of conditions and the following disclaimer.
//
//     Redistributions in binary form must reproduce the above
//     copyright notice, this list of conditions and the following
//     disclaimer in the documentation and/or other materials provided
//     with the distribution.
//
//     Neither the name of TransGaming Inc., Google Inc., 3DLabs Inc.
//     Ltd., nor the names of their contributors may be used to endorse
//     or promote products derived from this software without specific
//     prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
// FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
// INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
// BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
// LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
// LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
// ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.

#include "rohelper.h"

#include <cwchar>

#include "../start_error.h"

namespace rx {

bool RoHelper::Load(const char* name, HMODULE& module) {
  module = LoadLibraryA(name);
  if (module == nullptr) {
    mStatus = LastErrorResult();
    mFailedCall = name;
  }
  return module != nullptr;
}

template <typename T>
bool RoHelper::Find(HMODULE module, const char* name, T*& function) {
  function = reinterpret_cast<T*>(GetProcAddress(module, name));
  if (function == nullptr) {
    mStatus = LastErrorResult();
    mFailedCall = name;
  }
  return function != nullptr;
}

// Loads everything at run time, so that an app still starts on a Windows
// version without these functions and gets an error for the webview only.
RoHelper::RoHelper(RO_INIT_TYPE init_type) {
  if (!Load("ComBase.dll", mComBaseModule) ||
      !Find(mComBaseModule, "WindowsCreateStringReference",
            mFpWindowsCreateStringReference) ||
      !Find(mComBaseModule, "RoGetActivationFactory",
            mFpGetActivationFactory) ||
      !Find(mComBaseModule, "RoInitialize", mFpRoInitialize) ||
      !Find(mComBaseModule, "RoUninitialize", mFpRoUninitialize) ||
      !Load("coremessaging.dll", mCoreMessagingModule) ||
      !Find(mCoreMessagingModule, "CreateDispatcherQueueController",
            mFpCreateDispatcherQueueController)) {
    return;
  }

  mStatus = mFpRoInitialize(init_type);
  mFailedCall = "RoInitialize";
  // Only S_OK/S_FALSE add an apartment reference that we must release.
  // RPC_E_CHANGED_MODE leaves WinRT usable but takes no reference.
  mShouldUninitialize = SUCCEEDED(mStatus);
  if (mShouldUninitialize || mStatus == RPC_E_CHANGED_MODE) {
    mStatus = S_OK;
  }
}

RoHelper::~RoHelper() {
  if (mShouldUninitialize) {
    mFpRoUninitialize();
  }

  if (mCoreMessagingModule != nullptr) {
    FreeLibrary(mCoreMessagingModule);
  }

  if (mComBaseModule != nullptr) {
    FreeLibrary(mComBaseModule);
  }
}

HRESULT RoHelper::GetActivationFactory(PCWSTR className, const IID& interfaceId,
                                       void** factory) {
  HSTRING name;
  HSTRING_HEADER header;
  const HRESULT hr = mFpWindowsCreateStringReference(
      className, static_cast<UINT32>(wcslen(className)), &header, &name);
  return FAILED(hr) ? hr : mFpGetActivationFactory(name, interfaceId, factory);
}

HRESULT RoHelper::CreateDispatcherQueueController(
    DispatcherQueueOptions options,
    ABI::Windows::System::IDispatcherQueueController**
        dispatcherQueueController) {
  return mFpCreateDispatcherQueueController(options, dispatcherQueueController);
}

}  // namespace rx
