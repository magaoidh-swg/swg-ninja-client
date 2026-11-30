// DetailAppearanceTemplate.cpp -- see DetailAppearanceTemplate.h.
#include "DetailAppearanceTemplate.h"

namespace swg_empirical {

using namespace ApprIff;

namespace
{
    const Tag TAG_INFO = TAG(I, N, F, O);

    // FORM RADR / TEST / WRIT : INFO int32 hasShape, [FORM IDTL]
    bool loadShape(Iff &iff, Tag formTag, IndexedTriangleList &out)
    {
        enterForm(iff, formTag);
        enterChunk(iff, TAG_INFO);
        bool has = iff.read_int32() != 0;
        exitChunk(iff);
        if (has) out = ApprIff::readIndexedTriangleList(iff);
        exitForm(iff);
        return has;
    }

    void checkEnd(Iff &iff, const char *what)
    {
        if (!iff.atEndOfForm()) throw AppearanceError(std::string("trailing data after ") + what);
    }
}

DetailAppearanceTemplate DetailAppearanceTemplate::load(Iff &iff)
{
    DetailAppearanceTemplate d;
    enterForm(iff, TAG(D, T, L, A));
    d.version = enterVersionForm(iff);
    if (d.version < 5 || d.version > 7) throw AppearanceError("DTLA version " + std::to_string(d.version));
    d.appearance = AppearanceTemplateBase::load(iff);
    if (d.version >= 6)
    {
        enterChunk(iff, TAG(P, I, V, T));
        d.hasPivot = true;
        d.lodFlags = iff.read_uint8();
        exitChunk(iff);
    }
    enterChunk(iff, TAG_INFO);
    while (iff.getChunkLengthLeft())
    {
        Child c;
        c.id = iff.read_int32();
        c.nearDistance = iff.read_float();
        c.farDistance = iff.read_float();
        d.children.push_back(c);
    }
    exitChunk(iff);
    enterForm(iff, TAG(D, A, T, A));
    while (!iff.atEndOfForm())
    {
        enterChunk(iff, TAG(C, H, L, D));
        int32_t id = iff.read_int32();
        std::string name = readString(iff);
        exitChunk(iff);
        bool found = false;
        for (Child &c : d.children)
            if (c.id == id)   // DetailAppearanceTemplate::findChild: first match
            {
                c.appearanceName = name;
                found = true;
                break;
            }
        if (!found) throw AppearanceError("CHLD id " + std::to_string(id) + " has no INFO entry");
    }
    exitForm(iff);
    for (const Child &c : d.children) if (c.appearanceName.empty()) ++d.unnamedChildren;
    if (d.version >= 7) d.hasRadarShape = loadShape(iff, TAG(R, A, D, R), d.radarShape);
    d.hasTestShape = loadShape(iff, TAG(T, E, S, T), d.testShape);
    d.hasWriteShape = loadShape(iff, TAG(W, R, I, T), d.writeShape);
    exitForm(iff);
    exitForm(iff);
    return d;
}

DetailAppearanceTemplate DetailAppearanceTemplate::loadFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    DetailAppearanceTemplate d = load(iff);
    checkEnd(iff, "FORM DTLA");
    return d;
}

ComponentAppearanceTemplate ComponentAppearanceTemplate::load(Iff &iff)
{
    ComponentAppearanceTemplate c;
    enterForm(iff, TAG(C, M, P, A));
    c.version = enterVersionForm(iff);
    if (c.version < 3 || c.version > 5) throw AppearanceError("CMPA version " + std::to_string(c.version));
    c.appearance = AppearanceTemplateBase::load(iff);
    if (c.version >= 5) c.hasRadarShape = loadShape(iff, TAG(R, A, D, R), c.radarShape);
    while (!iff.atEndOfForm())
    {
        enterChunk(iff, TAG(P, A, R, T));
        Component p;
        p.appearanceName = readString(iff);
        p.transform = readTransform(iff);
        exitChunk(iff);
        c.components.push_back(p);
    }
    exitForm(iff);
    exitForm(iff);
    return c;
}

ComponentAppearanceTemplate ComponentAppearanceTemplate::loadFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    ComponentAppearanceTemplate c = load(iff);
    checkEnd(iff, "FORM CMPA");
    return c;
}

AppearanceRedirector loadAppearanceRedirectorFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    AppearanceRedirector r = AppearanceRedirector::load(iff);
    checkEnd(iff, "FORM APT");
    return r;
}

} // namespace swg_empirical