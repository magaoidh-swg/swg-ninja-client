// no original counterpart: the settings the plugin hands DXVK through its environment variable DXVK_CONFIG ([ClientImprovements] renderer=vulkan).
// DxvkConfig.h
//
// DXVK's Direct3D 9 makes the process DPI aware itself (its option d3d9.dpiAware, on by default: SetProcessDPIAware when the Direct3D 9 object is made).
// With [ClientImprovements] dpiAware=0 the client stays DPI unaware as the original does, so that Windows stretches its window on a scaled display; the plugin
// then turns DXVK's option off before it loads DXVK, by adding "d3d9.dpiAware = False" to DXVK_CONFIG.  A DXVK_CONFIG that names d3d9.dpiAware already is
// the user's own choice and stays as it is.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_DXVKCONFIG_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_DXVKCONFIG_H

#include <string>

namespace DxvkConfig
{
    // the entry the plugin adds; DXVK_CONFIG separates its entries with ';'
    const char *const cms_dpiUnawareEntry = "d3d9.dpiAware = False";

    // True when the DXVK_CONFIG text sets d3d9.dpiAware (an entry whose key, without the blanks around it, is that name).
    bool setsDpiAware(const std::string &dxvkConfig);

    // The DXVK_CONFIG text that keeps DXVK from making the process DPI aware: `dxvkConfig` with cms_dpiUnawareEntry appended (alone when it is empty), or
    // `dxvkConfig` as it is when it sets d3d9.dpiAware itself.
    std::string withDpiUnaware(const std::string &dxvkConfig);
}

#endif
