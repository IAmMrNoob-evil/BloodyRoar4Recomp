// SPDX-License-Identifier: GPL-3.0+
// PCSX2 includes the Agility SDK's <directx/d3d12.h>; the Windows SDK's d3d12.h has nearly all it
// uses. Two newer names are added here:
// - ID3D12Device16 is optional in PCSX2 (it falls back to CheckFeatureSupport when the query fails).
//   This stand-in has its own made-up id, so the query always fails and the older call is used.
// - D3D12_MESSAGE_ID_DEPTH_STENCIL_FORMAT_UNUSED only appears in a debug-layer filter list.
#pragma once
#include <d3d12.h>

#ifndef __ID3D12Device16_INTERFACE_DEFINED__
struct __declspec(uuid("5c1d9b44-7a1e-4f0b-9a7d-7b2e1c0a5e16")) ID3D12Device16 : public ID3D12Device14
{
    virtual HRESULT STDMETHODCALLTYPE CheckFeatureSupport1(D3D12_FEATURE, void *, UINT, UINT) = 0;
};
#endif

#define D3D12_MESSAGE_ID_DEPTH_STENCIL_FORMAT_UNUSED static_cast<D3D12_MESSAGE_ID>(D3D12_MESSAGE_ID_UNKNOWN)
