// no original counterpart.  See AnisotropicFiltering.h.
// AnisotropicFiltering.cpp
#include "AnisotropicFiltering.h"

namespace AnisotropicFiltering
{
    unsigned levelFor(bool improvementsEnabled, int requested, unsigned deviceMaxAnisotropy, bool deviceMinifiesAnisotropic)
    {
        if (!improvementsEnabled || requested <= 1 || !deviceMinifiesAnisotropic || deviceMaxAnisotropy <= 1)
            return 0;
        const unsigned asked = static_cast<unsigned>(requested);
        return asked < deviceMaxAnisotropy ? asked : deviceMaxAnisotropy;
    }

    Verdict classify(const Stage &stage)
    {
        if (stage.globalTexture)
            return V_globalTexture;
        if (stage.tag == cms_lookupTag)
            return V_lookupTexture;
        if (!stage.hasTexture)
            return V_noTexture;
        if (stage.cubeMap)
            return V_cubeMap;
        if (stage.renderTarget)
            return V_renderTarget;
        if (stage.mipmapLevels == 1)
            return V_notMipmapped;
        if (!stage.depthTest)
            return V_noDepthTest;
        if (stage.mipFilter != cms_filterPoint && stage.mipFilter != cms_filterLinear)
            return V_noMipFilter;
        if (stage.minFilter != cms_filterLinear && stage.minFilter != cms_filterAnisotropic)
            return V_notLinear;
        if (stage.dataMaxAnisotropy > 1)
            return V_dataAnisotropy;
        return V_anisotropic;
    }

    const char *verdictName(Verdict verdict)
    {
        switch (verdict)
        {
        case V_anisotropic: return "anisotropic";
        case V_globalTexture: return "global texture";
        case V_lookupTexture: return "lookup texture";
        case V_noTexture: return "no texture";
        case V_cubeMap: return "cube map";
        case V_renderTarget: return "render target";
        case V_notMipmapped: return "not mipmapped";
        case V_noDepthTest: return "no depth test";
        case V_noMipFilter: return "no mip filter";
        case V_notLinear: return "not linear";
        case V_dataAnisotropy: return "the data's anisotropy";
        default: return "?";
        }
    }
}
