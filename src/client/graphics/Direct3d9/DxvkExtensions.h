// DxvkExtensions.h -- DXVK's own Direct3D 9 extension interfaces, as far as the HDR output uses them (new code, no counterpart in the original).
//
// DXVK (https://github.com/doitsujin/dxvk, zlib licence) is the Direct3D 9 implementation on Vulkan that [ClientImprovements] renderer=vulkan loads
// (Direct3d9Renderer.cpp).  Besides Direct3D 9 it answers two interfaces of its own that give a Direct3D 9 program what Direct3D 9 lacks for HDR: the
// colour space of the swap chain, its HDR metadata, and back buffer formats beyond Direct3D 9's windowed list.  They are declared here from their binary
// interface as DXVK v3.2 publishes it (src/d3d9/d3d9_interfaces.h at tag v3.2): the IIDs, the order of the methods and their argument types.  Nothing
// is copied: the declarations are written for this plugin, and the Vulkan types they take are spelled out below (the tree has no Vulkan headers).
//
// Which object answers which interface (DXVK v3.2, read in the sources for this file):
//   ID3D9VkExtInterface  the IDirect3D9 / IDirect3D9Ex object (D3D9InterfaceEx::QueryInterface).  The device does not answer it; from a device it is
//                        reached through IDirect3DDevice9::GetDirect3D.
//   ID3D9VkExtSwapchain  a swap chain (D3D9SwapChainEx::QueryInterface), e.g. the implicit one of IDirect3DDevice9::GetSwapChain(0).  The device does not
//                        answer it either (its QueryInterface logs an unknown interface).  AddRef / Release / QueryInterface of the extension object are
//                        the swap chain's own.
// The system's Direct3D 9 answers neither.  Another DXVK version may lack them or order them differently: a failed QueryInterface is handled (no
// HDR); a changed method order is not detectable, so the plugin pins v3.2's layout here.
//
// Facts of DXVK v3.2 the users of these interfaces rely on (read in the sources):
//   * ID3D9VkExtInterface::UnlockAdditionalFormats sets a flag on the IDirect3D9 object; a device copies it once, when it is created.  So it is called
//     before CreateDevice(Ex) or it has no effect on that device.  It lets Reset accept a D3DFMT_A16B16G16R16F back buffer (scRGB).
//   * ID3D9VkExtSwapchain::CheckColorSpaceSupport asks the swap chain's current window presenter without a null check: call it only on a swap chain
//     of a device that was created (or Reset) successfully on a live window.  It answers true also when the surface offers only the colour space's
//     fallback partner (scRGB <-> HDR10), which DXVK's present blit then converts to.
//   * ID3D9VkExtSwapchain::GetCurrentOutputDesc reads the EDID of the swap chain's full screen monitor; in a window, of the primary monitor.
//   * ID3D9VkExtSwapchain::UnlockAdditionalFormats is deprecated in v3.2 and forwards to the object's ID3D9VkExtInterface.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <unknwn.h>

#include <cstdint>

namespace DxvkExt
{
    // VkColorSpaceKHR values (Vulkan 1.0 VK_KHR_surface, VK_EXT_swapchain_colorspace): an enum of 32 bits in the Vulkan ABI
    typedef int32_t VkColorSpace;
    const VkColorSpace kColorSpaceSrgbNonlinear = 0;                 // VK_COLOR_SPACE_SRGB_NONLINEAR_KHR: the SDR swap chain
    const VkColorSpace kColorSpaceExtendedSrgbLinear = 1000104002;   // VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT: scRGB (linear, 1.0 = 80 nits)
    const VkColorSpace kColorSpaceHdr10St2084 = 1000104008;          // VK_COLOR_SPACE_HDR10_ST2084_EXT: HDR10 (BT.2020 primaries, the PQ curve)

    // VkXYColorEXT / VkHdrMetadataEXT (VK_EXT_hdr_metadata): the layout SetHDRMetaData reads
    struct VkXYColor { float x, y; };
    struct VkHdrMetadata
    {
        uint32_t sType;                    // VK_STRUCTURE_TYPE_HDR_METADATA_EXT = 1000105000
        const void *pNext;
        VkXYColor displayPrimaryRed, displayPrimaryGreen, displayPrimaryBlue, whitePoint;
        float maxLuminance, minLuminance, maxContentLightLevel, maxFrameAverageLightLevel;
    };
    const uint32_t kStructureTypeHdrMetadata = 1000105000;

    // D3D9VkExtOutputMetadata (GetCurrentOutputDesc): CIE 1931 xy chromaticities and luminances in nits
    struct OutputMetadata
    {
        float redPrimary[2], greenPrimary[2], bluePrimary[2], whitePoint[2];
        float minLuminance, maxLuminance, maxFullFrameLuminance;
    };

    // {13776e93-4aa9-430a-a4ec-fe9e281181d5}
    const GUID IID_ID3D9VkExtSwapchain = { 0x13776e93, 0x4aa9, 0x430a, { 0xa4, 0xec, 0xfe, 0x9e, 0x28, 0x11, 0x81, 0xd5 } };
    // {65b55086-e3e3-4c3e-b3a0-86815cce2c4c}
    const GUID IID_ID3D9VkExtInterface = { 0x65b55086, 0xe3e3, 0x4c3e, { 0xb3, 0xa0, 0x86, 0x81, 0x5c, 0xce, 0x2c, 0x4c } };

    // The swap chain's extension: five methods after IUnknown's three, in this order
    struct ID3D9VkExtSwapchain : public IUnknown
    {
        virtual BOOL STDMETHODCALLTYPE CheckColorSpaceSupport(VkColorSpace colorSpace) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetColorSpace(VkColorSpace colorSpace) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetHDRMetaData(const VkHdrMetadata *metadata) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetCurrentOutputDesc(OutputMetadata *outputDesc) = 0;
        virtual void STDMETHODCALLTYPE UnlockAdditionalFormats() = 0;   // deprecated in v3.2 (see above)
    };

    // The Direct3D 9 object's extension: one method after IUnknown's three
    struct ID3D9VkExtInterface : public IUnknown
    {
        virtual void STDMETHODCALLTYPE UnlockAdditionalFormats() = 0;
    };
}
