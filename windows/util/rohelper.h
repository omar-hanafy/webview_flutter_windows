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

#pragma once

#include <dispatcherqueue.h>
#include <roapi.h>
#include <windows.ui.composition.interop.h>

namespace rx {
class RoHelper {
 public:
  RoHelper(RO_INIT_TYPE init_type);
  ~RoHelper();
  RoHelper(const RoHelper&) = delete;
  RoHelper& operator=(const RoHelper&) = delete;

  // S_OK if the Windows Runtime can be used on this thread. Otherwise the error
  // of failed_call(), and no other member may be called.
  HRESULT status() const { return mStatus; }
  const char* failed_call() const { return mFailedCall; }

  HRESULT GetActivationFactory(PCWSTR className, const IID& interfaceId,
                               void** factory);
  HRESULT CreateDispatcherQueueController(
      DispatcherQueueOptions options,
      ABI::Windows::System::IDispatcherQueueController**
          dispatcherQueueController);

 private:
  using WindowsCreateStringReference_ = HRESULT __stdcall(PCWSTR, UINT32,
                                                          HSTRING_HEADER*,
                                                          HSTRING*);

  using GetActivationFactory_ = HRESULT __stdcall(HSTRING, REFIID, void**);

  using CreateDispatcherQueueController_ =
      HRESULT __stdcall(DispatcherQueueOptions,
                        ABI::Windows::System::IDispatcherQueueController**);

  using RoInitialize_ = HRESULT __stdcall(RO_INIT_TYPE);
  using RoUninitialize_ = void __stdcall();

  // Both record the error and return false when they fail.
  bool Load(const char* name, HMODULE& module);
  template <typename T>
  bool Find(HMODULE module, const char* name, T*& function);

  WindowsCreateStringReference_* mFpWindowsCreateStringReference = nullptr;
  GetActivationFactory_* mFpGetActivationFactory = nullptr;
  CreateDispatcherQueueController_* mFpCreateDispatcherQueueController =
      nullptr;
  RoInitialize_* mFpRoInitialize = nullptr;
  RoUninitialize_* mFpRoUninitialize = nullptr;

  HRESULT mStatus = E_FAIL;
  const char* mFailedCall = "";
  // True only when this instance actually initialized the apartment (RoInitialize
  // returned S_OK/S_FALSE), so the destructor balances it with RoUninitialize.
  // RPC_E_CHANGED_MODE means WinRT is usable but we took no reference, so we
  // must NOT uninitialize in that case.
  bool mShouldUninitialize = false;

  HMODULE mComBaseModule = nullptr;
  HMODULE mCoreMessagingModule = nullptr;
};
}  // namespace rx
