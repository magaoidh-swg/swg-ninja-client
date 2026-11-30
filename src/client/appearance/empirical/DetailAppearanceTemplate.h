// DetailAppearanceTemplate.h -- LOD appearance (.lod, FORM DTLA) and component appearance (.cmp, FORM CMPA).
#ifndef SWG_APPEARANCE_DETAILAPPEARANCETEMPLATE_H
#define SWG_APPEARANCE_DETAILAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"

namespace swg_empirical {

struct DetailAppearanceTemplate
{
    struct Child
    {
        int32_t id = 0;
        float nearDistance = 0, farDistance = 0;
        std::string appearanceName;       // empty if the entry's id was never named (see namedChildren note)
    };
    int version = 0;                      // 5 / 6 / 7
    AppearanceTemplateBase appearance;
    bool hasPivot = false;                // PIVT chunk (v6+)
    uint8_t lodFlags = 0;                 // PIVT byte: bit0 usePivotPoint
    std::vector<Child> children;          // INFO entries in file order; names filled from FORM DATA / CHLD (first entry with that id)
    int unnamedChildren = 0;              // entries left without a name (1 file: decal_graffiti_imperial_01r2.lod repeats id 1)
    bool hasRadarShape = false, hasTestShape = false, hasWriteShape = false;
    IndexedTriangleList radarShape, testShape, writeShape;

    static DetailAppearanceTemplate load(Iff &iff);   // enters FORM DTLA
    static DetailAppearanceTemplate loadFile(const std::vector<uint8_t> &bytes);
};

struct ComponentAppearanceTemplate
{
    struct Component
    {
        std::string appearanceName;       // path of the part's appearance (.lod / .msh / .prt / .apt ...)
        Transform transform;              // 3x4, translation in column 3
    };
    int version = 0;                      // 3 / 4 / 5
    AppearanceTemplateBase appearance;
    bool hasRadarShape = false;           // CMPA 0005 FORM RADR
    IndexedTriangleList radarShape;
    std::vector<Component> components;

    static ComponentAppearanceTemplate load(Iff &iff);   // enters FORM CMPA
    static ComponentAppearanceTemplate loadFile(const std::vector<uint8_t> &bytes);
};

AppearanceRedirector loadAppearanceRedirectorFile(const std::vector<uint8_t> &bytes);

} // namespace swg_empirical

#endif
