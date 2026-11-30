// ClientProceduralTerrainAppearanceTemplate (RTTI vtable, sizeof 0xa8)
// ClientTerrainAppearanceTemplate.h -- the client's procedural terrain appearance template: the shared template plus the preload of every shader / flora appearance the
// terrain files name, and the creator of the client appearance.
//
//
// The preload manager (0x18 bytes, +0 / +0xc two vectors): fetches every shader template of the shader group's families (ShaderTemplateList::fetch), every appearance
// template of the flora group's families (AppearanceTemplateList::fetch, then its preloadAssets, vtable +0xc) and every shader template of the radial group's families
// it releases them when it is deleted.  (The STLport helpers are the vector / map instantiations of these containers.)
// Deviations: a terrain file that does not load leaves the template at the constructor's defaults (as the shared template does) instead of Fatal; the reference tree has no
// "preload" for files whose families are empty.
#ifndef SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINAPPEARANCETEMPLATE_H
#define SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINAPPEARANCETEMPLATE_H

#include "ProceduralTerrainAppearanceTemplate.h"

#include <vector>

class ClientProceduralTerrainAppearance;
class Iff;
class ShaderTemplate;

class ClientProceduralTerrainAppearanceTemplate : public ProceduralTerrainAppearanceTemplate
{
public:
    static void install();
    static void remove();                                                           // the exit chain entry; nothing to release
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    ClientProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage);
    virtual ~ClientProceduralTerrainAppearanceTemplate();

    virtual Appearance *createAppearance() const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;

    // the number of fetched templates (tests): shaders, appearances
    int getPreloadedShaderCount() const;
    int getPreloadedAppearanceCount() const;

private:
    class PreloadManager;
    mutable PreloadManager *m_preloadManager;                                       // +0xa4
};

#endif
