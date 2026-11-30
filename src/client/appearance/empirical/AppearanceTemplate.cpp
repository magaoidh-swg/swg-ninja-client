// AppearanceTemplate.cpp -- see AppearanceTemplate.h.
#include "AppearanceTemplate.h"

namespace swg_empirical {

using namespace ApprIff;

namespace
{
    Sphere readSphereChunk(Iff &iff)
    {
        enterChunk(iff, TAG(S, P, H, R));
        Sphere s;
        s.setCenter(readVector(iff));
        s.setRadius(iff.read_float());
        exitChunk(iff);
        return s;
    }

    Sphere readSphereOld(Iff &iff)   // CNTR + RADI
    {
        Sphere s;
        enterChunk(iff, TAG(C, N, T, R));
        s.setCenter(readVector(iff));
        exitChunk(iff);
        enterChunk(iff, TAG(R, A, D, I));
        s.setRadius(iff.read_float());
        exitChunk(iff);
        return s;
    }

    // FORM EXSP (the generic Extent): version 0000 = CNTR/RADI, 0001 = SPHR
    Sphere loadExsp(Iff &iff, int *versionOut = nullptr)
    {
        enterForm(iff, TAG(E, X, S, P));
        int ver = enterVersionForm(iff);
        Sphere s;
        if (ver == 0) s = readSphereOld(iff);
        else if (ver == 1) s = readSphereChunk(iff);
        else throw AppearanceError("EXSP version " + std::to_string(ver));
        exitForm(iff);
        exitForm(iff);
        if (versionOut) *versionOut = ver;
        return s;
    }

    void readBoxChunk(Iff &iff, AxialBox &b)
    {
        enterChunk(iff, TAG_STR("BOX "));
        b.setMax(readVector(iff));
        b.setMin(readVector(iff));
        exitChunk(iff);
    }
}

Extent Extent::load(Iff &iff)
{
    if (iff.atEndOfForm() || !iff.isCurrentForm()) throw AppearanceError("expected an extent FORM");
    const Tag t = iff.getCurrentName();
    Extent e;
    if (t == TAG(N, U, L, L))
    {
        enterForm(iff, t);
        exitForm(iff);
        return e;
    }
    if (t == TAG(E, X, S, P))
    {
        e.kind = K_sphere;
        e.sphere = loadExsp(iff, &e.version);
        return e;
    }
    if (t == TAG(E, X, B, X))
    {
        e.kind = K_box;
        enterForm(iff, t);
        e.version = enterVersionForm(iff);
        if (e.version == 0)
        {
            readBoxChunk(iff, e.box);
            e.sphere = readSphereOld(iff);
        }
        else if (e.version == 1)
        {
            e.sphere = loadExsp(iff);
            readBoxChunk(iff, e.box);
        }
        else throw AppearanceError("EXBX version " + std::to_string(e.version));
        exitForm(iff);
        exitForm(iff);
        return e;
    }
    if (t == TAG(X, C, Y, L))
    {
        e.kind = K_cylinder;
        enterForm(iff, t);
        e.version = enterVersionForm(iff);
        if (e.version != 0) throw AppearanceError("XCYL version");
        enterChunk(iff, TAG(C, Y, L, N));
        for (int i = 0; i < 5; ++i) e.cylinder[i] = iff.read_float();
        exitChunk(iff);
        exitForm(iff);
        exitForm(iff);
        return e;
    }
    if (t == TAG(X, O, C, L))
    {
        e.kind = K_orientedCylinder;
        enterForm(iff, t);
        e.version = enterVersionForm(iff);
        if (e.version != 0) throw AppearanceError("XOCL version");
        enterChunk(iff, TAG(O, C, Y, L));
        for (int i = 0; i < 8; ++i) e.cylinder[i] = iff.read_float();
        exitChunk(iff);
        exitForm(iff);
        exitForm(iff);
        return e;
    }
    if (t == TAG(C, M, P, T) || t == TAG(D, T, A, L))
    {
        e.kind = (t == TAG(C, M, P, T)) ? K_component : K_detail;
        enterForm(iff, t);
        e.version = enterVersionForm(iff);
        if (e.version != 0) throw AppearanceError("composite extent version");
        enterForm(iff, TAG(C, P, S, T));
        int cv = enterVersionForm(iff);
        if (cv != 0) throw AppearanceError("CPST version");
        while (!iff.atEndOfForm()) e.children.push_back(Extent::load(iff));
        exitForm(iff);
        exitForm(iff);
        exitForm(iff);
        exitForm(iff);
        return e;
    }
    if (t == TAG(C, M, S, H))
    {
        e.kind = K_mesh;
        enterForm(iff, t);
        e.version = enterVersionForm(iff);
        if (e.version != 0) throw AppearanceError("CMSH version");
        e.mesh = readIndexedTriangleList(iff);
        exitForm(iff);
        exitForm(iff);
        return e;
    }
    throw AppearanceError("unsupported extent form " + tagToString(t));
}

std::vector<Hardpoint> AppearanceTemplateBase::loadHardpoints(Iff &iff)
{
    std::vector<Hardpoint> out;
    if (enterOptionalForm(iff, TAG(H, P, T, S)))
    {
        while (!iff.atEndOfForm())
        {
            enterChunk(iff, TAG(H, P, N, T));
            Hardpoint h;
            h.transform = readTransform(iff);
            h.name = readString(iff);
            exitChunk(iff);
            out.push_back(h);
        }
        exitForm(iff);
    }
    return out;
}

AppearanceTemplateBase AppearanceTemplateBase::load(Iff &iff)
{
    AppearanceTemplateBase a;
    enterForm(iff, TAG(A, P, P, R));
    a.version = enterVersionForm(iff);
    if (a.version != 3) throw AppearanceError("APPR version " + std::to_string(a.version) + " (only 0003 occurs in the data)");
    a.extent = Extent::load(iff);
    a.collisionExtent = Extent::load(iff);
    a.hardpoints = loadHardpoints(iff);
    enterForm(iff, TAG(F, L, O, R));
    enterChunk(iff, TAG(D, A, T, A));
    a.hasFloor = iff.read_uint8() != 0;
    if (a.hasFloor) a.floorName = readString(iff);
    exitChunk(iff);
    exitForm(iff);
    exitForm(iff);   // version form
    exitForm(iff);   // APPR
    return a;
}

AppearanceRedirector AppearanceRedirector::load(Iff &iff)
{
    AppearanceRedirector r;
    enterForm(iff, TAG_STR("APT "));
    int ver = enterVersionForm(iff);
    if (ver != 0) throw AppearanceError("APT version " + std::to_string(ver));
    enterChunk(iff, TAG(N, A, M, E));
    // data defect: one file (thm_corl_skyskraper_s01r.apt) stores the name without its terminating NUL
    size_t total = iff.getChunkLengthTotal();
    r.targetName = readString(iff, true);
    r.nameHadNoTerminator = (r.targetName.size() == total);
    exitChunk(iff);
    exitForm(iff);
    exitForm(iff);
    return r;
}

} // namespace swg_empirical