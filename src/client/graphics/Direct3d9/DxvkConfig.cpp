// no original counterpart: see DxvkConfig.h
#include "DxvkConfig.h"

namespace
{
    std::string trimmed(const std::string &s)
    {
        const size_t first = s.find_first_not_of(" \t\r\n"), last = s.find_last_not_of(" \t\r\n");
        return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
    }
}

bool DxvkConfig::setsDpiAware(const std::string &dxvkConfig)
{
    size_t start = 0;
    while (start <= dxvkConfig.size())
    {
        const size_t end = dxvkConfig.find(';', start);
        const std::string entry = dxvkConfig.substr(start, end == std::string::npos ? std::string::npos : end - start);
        const size_t equals = entry.find('=');
        if (equals != std::string::npos && trimmed(entry.substr(0, equals)) == "d3d9.dpiAware") return true;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return false;
}

std::string DxvkConfig::withDpiUnaware(const std::string &dxvkConfig)
{
    if (setsDpiAware(dxvkConfig)) return dxvkConfig;
    const std::string kept = trimmed(dxvkConfig);
    if (kept.empty()) return cms_dpiUnawareEntry;
    return kept + (kept.back() == ';' ? " " : "; ") + cms_dpiUnawareEntry;
}
