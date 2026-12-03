// ClientImprovements.cpp -- see ClientImprovements.h.
#include "ClientImprovements.h"

#include "ConfigFile.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

bool ClientImprovements::isEnabled(const ConfigFile &config)
{
    return config.getKeyBool(cms_section, "enabled", 0, true);
}

bool ClientImprovements::isOn(const ConfigFile &config, const char *key)
{
    return isEnabled(config) && config.getKeyBool(cms_section, key, 0, true);
}

bool ClientImprovements::getFrameRateLimit(const ConfigFile &config, float &limit)
{
    if (!isEnabled(config))
        return false;
    std::string text = config.getKeyString(cms_section, "frameRateLimit", 0, "");
    for (size_t i = 0; i < text.size(); ++i)
        text[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
    if (text.empty() || text == "auto" || text == "refresh")
        return false;
    // a value that is not a number keeps the default (ConfigFile::getKeyFloat's atof would make it 0: no limit at all)
    char *end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(parsed))
        return false;
    const float value = config.getKeyFloat(cms_section, "frameRateLimit", 0, -1.0f);
    if (!(value >= 0.0f))
        return false;
    limit = value > cms_maximumFrameRateLimit ? cms_maximumFrameRateLimit : value;
    return true;
}

int ClientImprovements::getMaxFrameLatency(const ConfigFile &config)
{
    if (!isOn(config, "d3d9Ex"))
        return 0;
    const int value = config.getKeyInt(cms_section, "maxFrameLatency", 0, 1);
    if (value <= 0)
        return 0;
    return value > cms_maximumFrameLatency ? cms_maximumFrameLatency : value;
}

int ClientImprovements::getFastLoadingScreenFrameRate(const ConfigFile &config)
{
    if (!isOn(config, "fastLoadingScreen"))
        return -1;
    const std::string text = config.getKeyString(cms_section, "fastLoadingScreenFrameRate", 0, "");
    // a value that is not a number keeps the default (ConfigFile::getKeyInt's atoi would make it 0: no limit at all)
    char *end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (text.empty() || end == text.c_str() || !std::isfinite(parsed) || parsed < 0.0)
        return cms_defaultLoadingFrameRate;
    const int value = config.getKeyInt(cms_section, "fastLoadingScreenFrameRate", 0, cms_defaultLoadingFrameRate);
    if (value < 0)
        return cms_defaultLoadingFrameRate;
    const int maximum = static_cast<int>(cms_maximumFrameRateLimit);
    return value > maximum ? maximum : value;
}

int ClientImprovements::getAnisotropicFiltering(const ConfigFile &config)
{
    if (!isEnabled(config))
        return 0;
    const int level = config.getKeyInt(cms_section, "anisotropicFiltering", 0, cms_defaultAnisotropicFiltering);
    return level > 1 ? level : 0;
}
int ClientImprovements::getUiScale(const ConfigFile &config)
{
    if (!isEnabled(config))
        return cms_defaultUiScale;
    const int percent = config.getKeyInt(cms_section, "uiScale", 0, cms_defaultUiScale);
    if (percent <= 0)
        return cms_defaultUiScale;
    return percent < cms_minimumUiScale ? cms_minimumUiScale : percent > cms_maximumUiScale ? cms_maximumUiScale : percent;
}


char ClientImprovements::applyEnvironmentSwitch(ConfigFile &config)
{
    const char *const value = std::getenv(cms_environmentSwitch);
    if (!value || (value[0] != '0' && value[0] != '1') || value[1] != 0)
        return 0;
    config.loadString(std::string("[") + cms_section + "]\nenabled=" + value + "\n", ".", std::string("<") + cms_environmentSwitch + ">");
    return value[0];
}

std::string ClientImprovements::applyEnvironmentValue(ConfigFile &config, const char *variable, const char *key)
{
    const char *const value = (variable && key) ? std::getenv(variable) : nullptr;
    if (!value)
        return std::string();
    const size_t length = std::strlen(value);
    if (length == 0 || length > 16)
        return std::string();
    for (size_t i = 0; i < length; ++i)
        if (!std::isalnum(static_cast<unsigned char>(value[i])) && value[i] != '.')
            return std::string();
    config.loadString(std::string("[") + cms_section + "]\n" + key + "=" + value + "\n", ".", std::string("<") + variable + ">");
    return std::string(value);
}

std::string ClientImprovements::describe(const ConfigFile &config)
{
    const auto state = [&config](const char *key) { return isOn(config, key) ? "on" : "off"; };
    std::string text = std::string("enabled=") + (isEnabled(config) ? "1" : "0");
    text += std::string("; gpuSkinning ") + state("gpuSkinning");
    // the plugin's sub-keys of d3d9Ex (Direct3d9Ex.cpp readConfig reads them only when d3d9Ex is on): the flip model, keep swap chain, no DirectDraw and retry create
    const auto subState = [&config](const char *key) { return isOn(config, "d3d9Ex") && isOn(config, key) ? "on" : "off"; };
    const int latency = getMaxFrameLatency(config);
    text += std::string(", d3d9Ex ") + state("d3d9Ex") + " (flip model " + subState("d3d9ExFlipModel") + ", keep swap chain " + subState("d3d9ExKeepSwapChain") +
            ", no DirectDraw " + subState("d3d9ExNoDirectDraw") + ", retry create " + subState("d3d9ExRetryCreate") + ", max frame latency " +
            (latency > 0 ? std::to_string(latency) : std::string("off")) + ")";
    text += std::string(", parallelLoading ") + state("parallelLoading");
    text += std::string(", boundedCaches ") + state("boundedCaches");
    text += std::string(", safeTeardown ") + state("safeTeardown");
    float limit = 0.0f;
    if (!isEnabled(config))
        text += ", frameRateLimit off";
    else if (getFrameRateLimit(config, limit))
    {
        char number[32];
        std::snprintf(number, sizeof(number), "%g", static_cast<double>(limit));
        text += std::string(", frameRateLimit ") + number;
    }
    else
        text += ", frameRateLimit auto";
    text += std::string(", framePacing ") + state("framePacing");
    text += std::string(", dpiAware ") + state("dpiAware");
    text += std::string(", shaderCache ") + state("shaderCache");            // read by the graphics plugin, Direct3d9ShaderBuild.cpp
    text += std::string(", fastRendering ") + state("fastRendering");      // read by the graphics plugin, Direct3d9StateCache.cpp
    text += std::string(", smoothPlay ") + state("smoothPlay");
    const int loadingFrameRate = getFastLoadingScreenFrameRate(config);
    text += std::string(", fastLoadingScreen ") + state("fastLoadingScreen");
    if (loadingFrameRate >= 0 && loadingFrameRate != cms_defaultLoadingFrameRate)
        text += loadingFrameRate == 0 ? std::string(" (no frame rate limit)") : " (" + std::to_string(loadingFrameRate) + " frames a second)";
    // the requested level (the plugin logs the level the device allows)
    const int anisotropy = getAnisotropicFiltering(config);
    text += anisotropy > 1 ? ", anisotropicFiltering " + std::to_string(anisotropy) : std::string(", anisotropicFiltering off");
    text += std::string(", fastAlters ") + state("fastAlters");
    text += std::string(", gpuBatchSkinning ") + state("gpuBatchSkinning");          // FullGeometrySkeletalAppearanceBatchRenderer; needs gpuSkinning
    text += std::string(", cachedShadowVolumes ") + state("cachedShadowVolumes");    // ShadowVolume
    text += std::string(", fastAppearances ") + state("fastAppearances");  // SkeletalAppearance2::configureFastAppearances
    text += std::string(", fastMessagePump ") + state("fastMessagePump");   // FrameStartImprovements, src/shared/foundation
    text += std::string(", fastFpuControl ") + state("fastFpuControl");     // X87ControlWordShadow, src/shared/foundation
    text += std::string(", fastGroundLoad ") + state("fastGroundLoad");     // FastGroundLoad, src/client/game/fastGroundLoad
    text += std::string(", fastObjectWork ") + state("fastObjectWork");     // Game::install -> FastAlters::setObjectWorkOn, src/shared/fastAlters
    text += std::string(", fastCollision ") + state("fastCollision");       // FastCollision::configure, src/shared/collision/fastCollision
    text += std::string(", fastCharacterSheet ") + state("fastCharacterSheet");   // ClientMain -> SwgCuiCharacterSheet::setShowOnAnswer
    return text;
}
