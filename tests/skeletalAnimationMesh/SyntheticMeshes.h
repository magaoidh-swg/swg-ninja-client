// SyntheticMeshes.h -- TEST-ONLY generator of synthetic .mgn / .lmg IFF files.
//
// The generator writes the FILE FORMAT from a structured specification (the spec is the independent source of truth: the unit test checks the loaders against the
// spec).  The byte layouts follow the formats the original's loaders read (SKMG 0002, 0003, 0004, BLT, PSDT, MLOD 0000).
#ifndef SWG_TESTS_SYNTHETICMESHES_H
#define SWG_TESTS_SYNTHETICMESHES_H

#include "SyntheticAnimations.h"

#include <array>
#include <set>

namespace SynthMesh
{
    using Synth::IffBuilder;
    using Synth::Rng;

    struct BlendSpec
    {
        std::string name;
        std::vector<std::pair<int, Vector> > positions, normals, dot3;
        struct Hp { int index; Vector position; Quaternion rotation; };
        std::vector<Hp> hardpoints;
    };

    struct HardpointSpec { std::string name, parent; Quaternion rotation; Vector position; };

    struct PrimSpec
    {
        bool occluded = false;
        std::vector<std::array<int, 3> > tris;
        std::vector<int> combos;            // per triangle, occluded primitives only
    };

    struct PsdSpec
    {
        std::string shader;
        std::vector<int> positionIndices, normalIndices, dot3Indices;
        std::vector<uint32_t> colors;       // ARGB
        std::vector<int> tcDims;
        std::vector<std::vector<float> > tcData;
        std::vector<PrimSpec> prims;
    };

    struct MgnSpec
    {
        int version = 4;
        int maxTransformsPerVertex = 2, maxTransformsPerShader = 8;
        std::vector<std::string> skeletons, transforms;
        std::vector<Vector> positions;
        std::vector<std::vector<std::pair<int, float> > > weights;
        std::vector<Vector> normals;
        std::vector<BlendSpec> blends;
        struct Dot3 { Vector v; float flip; };
        std::vector<Dot3> dot3;
        std::vector<HardpointSpec> staticHardpoints, dynamicHardpoints;
        std::vector<std::string> zoneNames;
        bool hasFullyOccluded = false;
        std::vector<int> fullyOccluded;
        std::vector<std::vector<int> > combos;
        std::vector<int> zonesThisOccludes;
        int layer = 3;
        std::vector<PsdSpec> psds;
        struct Tr { std::string name; std::vector<std::pair<int, uint32_t> > entries; };
        std::vector<Tr> textureRenderers;
    };

    inline const char *vtag(int v) { return v == 2 ? "0002" : (v == 3 ? "0003" : "0004"); }

    inline void writeBlend(IffBuilder &w, const BlendSpec &b, int version)
    {
        w.beginForm("BLT ");
        w.beginChunk("INFO");
        w.i32(static_cast<int>(b.positions.size()));
        w.i32(static_cast<int>(b.normals.size()));
        w.str(b.name);
        w.endChunk();
        if (!b.positions.empty()) { w.beginChunk("POSN"); for (auto &p : b.positions) { w.i32(p.first); w.vec(p.second); } w.endChunk(); }
        if (!b.normals.empty()) { w.beginChunk("NORM"); for (auto &p : b.normals) { w.i32(p.first); w.vec(p.second); } w.endChunk(); }
        if (version >= 4 && !b.dot3.empty())
        {
            w.beginChunk("DOT3"); w.i32(static_cast<int>(b.dot3.size())); for (auto &p : b.dot3) { w.i32(p.first); w.vec(p.second); } w.endChunk();
        }
        if (version >= 3 && !b.hardpoints.empty())
        {
            w.beginChunk("HPTS"); w.i16(static_cast<int>(b.hardpoints.size()));
            for (auto &h : b.hardpoints) { w.i16(h.index); w.vec(h.position); w.quat(h.rotation); }
            w.endChunk();
        }
        w.endForm();
    }

    inline void writeHardpoints(IffBuilder &w, const std::vector<HardpointSpec> &v)
    {
        w.i16(static_cast<int>(v.size()));
        for (auto &h : v) { w.str(h.name); w.str(h.parent); w.quat(h.rotation); w.vec(h.position); }
    }

    inline void writePsd(IffBuilder &w, const PsdSpec &p, int version)
    {
        w.beginForm("PSDT");
        w.beginChunk("NAME"); w.str(p.shader); w.endChunk();
        w.beginChunk("PIDX"); w.i32(static_cast<int>(p.positionIndices.size())); for (int i : p.positionIndices) w.i32(i); w.endChunk();
        if (!p.normalIndices.empty()) { w.beginChunk("NIDX"); for (int i : p.normalIndices) w.i32(i); w.endChunk(); }
        if (version >= 4 && !p.dot3Indices.empty()) { w.beginChunk("DOT3"); for (int i : p.dot3Indices) w.i32(i); w.endChunk(); }
        if (!p.colors.empty())
        {
            w.beginChunk("VDCL");
            for (uint32_t c : p.colors) { w.u8(c >> 24); w.u8(c >> 16); w.u8(c >> 8); w.u8(c); }
            w.endChunk();
        }
        if (!p.tcDims.empty())
        {
            w.beginChunk("TXCI"); w.i32(static_cast<int>(p.tcDims.size())); for (int d : p.tcDims) w.i32(d); w.endChunk();
            w.beginForm("TCSF");
            for (auto &set : p.tcData) { w.beginChunk("TCSD"); for (float f : set) w.f32(f); w.endChunk(); }
            w.endForm();
        }
        w.beginForm("PRIM");
        w.beginChunk("INFO"); w.i32(static_cast<int>(p.prims.size())); w.endChunk();
        for (auto &prim : p.prims)
        {
            w.beginChunk(prim.occluded ? "OITL" : "ITL ");
            w.i32(static_cast<int>(prim.tris.size()));
            for (size_t t = 0; t < prim.tris.size(); ++t)
            {
                if (prim.occluded) w.i16(prim.combos[t]);
                w.i32(prim.tris[t][0]); w.i32(prim.tris[t][1]); w.i32(prim.tris[t][2]);
            }
            w.endChunk();
        }
        w.endForm();
        w.endForm();
    }

    inline std::vector<uint8_t> buildMgn(const MgnSpec &s)
    {
        IffBuilder w;
        w.beginForm("SKMG");
        w.beginForm(vtag(s.version));
        w.beginChunk("INFO");
        w.i32(s.maxTransformsPerVertex); w.i32(s.maxTransformsPerShader);
        w.i32(static_cast<int>(s.skeletons.size())); w.i32(static_cast<int>(s.transforms.size()));
        w.i32(static_cast<int>(s.positions.size()));
        int twdt = 0; for (auto &v : s.weights) twdt += static_cast<int>(v.size());
        w.i32(twdt); w.i32(static_cast<int>(s.normals.size())); w.i32(static_cast<int>(s.psds.size())); w.i32(static_cast<int>(s.blends.size()));
        w.i16(static_cast<int>(s.zoneNames.size())); w.i16(static_cast<int>(s.combos.size())); w.i16(static_cast<int>(s.zonesThisOccludes.size())); w.i16(s.layer);
        w.endChunk();
        w.beginChunk("SKTM"); for (auto &n : s.skeletons) w.str(n); w.endChunk();
        w.beginChunk("XFNM"); for (auto &n : s.transforms) w.str(n); w.endChunk();
        w.beginChunk("POSN"); for (auto &p : s.positions) w.vec(p); w.endChunk();
        w.beginChunk("TWHD"); for (auto &v : s.weights) w.i32(static_cast<int>(v.size())); w.endChunk();
        w.beginChunk("TWDT"); for (auto &v : s.weights) for (auto &p : v) { w.i32(p.first); w.f32(p.second); } w.endChunk();
        if (!s.normals.empty()) { w.beginChunk("NORM"); for (auto &n : s.normals) w.vec(n); w.endChunk(); }
        if (s.version >= 4 && !s.dot3.empty())
        {
            w.beginChunk("DOT3"); w.i32(static_cast<int>(s.dot3.size()));
            for (auto &d : s.dot3) { w.vec(d.v); w.f32(d.flip); }
            w.endChunk();
        }
        if (s.version >= 3 && (!s.staticHardpoints.empty() || !s.dynamicHardpoints.empty()))
        {
            w.beginForm("HPTS");
            if (!s.staticHardpoints.empty()) { w.beginChunk("STAT"); writeHardpoints(w, s.staticHardpoints); w.endChunk(); }
            if (!s.dynamicHardpoints.empty()) { w.beginChunk("DYN "); writeHardpoints(w, s.dynamicHardpoints); w.endChunk(); }
            w.endForm();
        }
        if (!s.blends.empty())
        {
            w.beginForm("BLTS");
            for (auto &b : s.blends) writeBlend(w, b, s.version);
            w.endForm();
        }
        if (!s.zoneNames.empty()) { w.beginChunk("OZN "); for (auto &n : s.zoneNames) w.str(n); w.endChunk(); }
        if (s.hasFullyOccluded) { w.beginChunk("FOZC"); w.i16(static_cast<int>(s.fullyOccluded.size())); for (int z : s.fullyOccluded) w.i16(z); w.endChunk(); }
        if (!s.combos.empty())
        {
            w.beginChunk("OZC ");
            for (auto &c : s.combos) { w.i16(static_cast<int>(c.size())); for (int z : c) w.i16(z); }
            w.endChunk();
        }
        if (!s.zonesThisOccludes.empty()) { w.beginChunk("ZTO "); for (int z : s.zonesThisOccludes) w.i16(z); w.endChunk(); }
        for (auto &p : s.psds) writePsd(w, p, s.version);
        if (!s.textureRenderers.empty())
        {
            w.beginForm("TRTS");
            int entries = 0; for (auto &t : s.textureRenderers) entries += static_cast<int>(t.entries.size());
            w.beginChunk("INFO"); w.i32(static_cast<int>(s.textureRenderers.size())); w.i32(entries); w.endChunk();
            for (auto &t : s.textureRenderers)
            {
                w.beginChunk("TRT "); w.str(t.name); w.i32(static_cast<int>(t.entries.size()));
                for (auto &e : t.entries) { w.i32(e.first); w.u32(e.second); }
                w.endChunk();
            }
            w.endForm();
        }
        w.endForm();
        w.endForm();
        return w.bytes();
    }

    inline std::vector<uint8_t> buildLmg(const std::vector<std::string> &paths)
    {
        IffBuilder w;
        w.beginForm("MLOD");
        w.beginForm("0000");
        w.beginChunk("INFO"); w.i16(static_cast<int>(paths.size())); w.endChunk();
        for (auto &p : paths) { w.beginChunk("NAME"); w.str(p); w.endChunk(); }
        w.endForm();
        w.endForm();
        return w.bytes();
    }

    // ---- random spec -----------------------------------------------------------------------------------------------------------------
    inline Vector rvec(Rng &r, float s) { return Vector(r.range(-s, s), r.range(-s, s), r.range(-s, s)); }
    inline Quaternion rquat(Rng &r)
    {
        Quaternion q(r.range(-1, 1), r.range(-1, 1), r.range(-1, 1), r.range(-1, 1));
        const float m = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        return Quaternion(q.w / m, q.x / m, q.y / m, q.z / m);
    }

    inline MgnSpec randomMgn(Rng &r, int version, bool withDot3 = true)
    {
        MgnSpec s;
        s.version = version;
        const int transformCount = r.irange(2, 7);
        for (int i = 0; i < transformCount; ++i) s.transforms.push_back("joint_" + std::to_string(i));
        s.skeletons.push_back("appearance/skeleton_basic.skt");
        const int positionCount = r.irange(6, 40);
        for (int i = 0; i < positionCount; ++i)
        {
            s.positions.push_back(rvec(r, 1.5f));
            std::vector<std::pair<int, float> > w;
            const int n = r.irange(1, std::min(3, transformCount));
            float rest = 1.0f;
            std::set<int> used;
            for (int k = 0; k < n; ++k)
            {
                int t; do { t = r.irange(0, transformCount - 1); } while (used.count(t));
                used.insert(t);
                const float wt = (k == n - 1) ? rest : r.range(0.0f, rest);
                rest -= wt;
                w.push_back(std::make_pair(t, wt));
            }
            s.weights.push_back(w);
        }
        const int normalCount = r.irange(4, 30);
        for (int i = 0; i < normalCount; ++i) { Vector n = rvec(r, 1.0f); n.normalize(); s.normals.push_back(n); }
        if (version >= 4 && withDot3)
        {
            const int n = r.irange(3, 20);
            for (int i = 0; i < n; ++i) { Vector v = rvec(r, 1.0f); v.normalize(); MgnSpec::Dot3 d; d.v = v; d.flip = r.coin() ? 1.0f : -1.0f; s.dot3.push_back(d); }
        }
        if (version >= 3)
        {
            const int nStatic = r.irange(0, 3), nDyn = r.irange(0, 3);
            for (int i = 0; i < nStatic; ++i) { HardpointSpec h; h.name = "hp_static_" + std::to_string(i); h.parent = s.transforms[r.irange(0, transformCount - 1)]; h.rotation = rquat(r); h.position = rvec(r, 1.0f); s.staticHardpoints.push_back(h); }
            for (int i = 0; i < nDyn; ++i) { HardpointSpec h; h.name = "hp_dyn_" + std::to_string(i); h.parent = s.transforms[r.irange(0, transformCount - 1)]; h.rotation = rquat(r); h.position = rvec(r, 1.0f); s.dynamicHardpoints.push_back(h); }
        }
        const int blendCount = r.irange(0, 3);
        for (int b = 0; b < blendCount; ++b)
        {
            BlendSpec bs;
            bs.name = "blend_" + std::to_string(b);
            const int np = r.irange(1, positionCount);
            std::set<int> used;
            for (int k = 0; k < np; ++k) { int idx = r.irange(0, positionCount - 1); if (used.insert(idx).second) bs.positions.push_back(std::make_pair(idx, rvec(r, 0.2f))); }
            const int nn = r.irange(0, normalCount);
            used.clear();
            for (int k = 0; k < nn; ++k) { int idx = r.irange(0, normalCount - 1); if (used.insert(idx).second) bs.normals.push_back(std::make_pair(idx, rvec(r, 0.1f))); }
            if (!s.dot3.empty())
            {
                used.clear();
                for (int k = 0; k < r.irange(0, 5); ++k) { int idx = r.irange(0, static_cast<int>(s.dot3.size()) - 1); if (used.insert(idx).second) bs.dot3.push_back(std::make_pair(idx, rvec(r, 0.1f))); }
            }
            if (version >= 3 && !s.dynamicHardpoints.empty())
                for (int k = 0; k < r.irange(0, 2); ++k) { BlendSpec::Hp h; h.index = r.irange(0, static_cast<int>(s.dynamicHardpoints.size()) - 1); h.position = rvec(r, 0.1f); h.rotation = rquat(r); bs.hardpoints.push_back(h); }
            s.blends.push_back(bs);
        }
        const int zones = r.irange(0, 4);
        for (int z = 0; z < zones; ++z) s.zoneNames.push_back("zone_" + std::to_string(r.irange(0, 3)) + "_" + std::to_string(z));
        if (zones)
        {
            s.hasFullyOccluded = r.coin();
            if (s.hasFullyOccluded) for (int k = 0; k < r.irange(0, 2); ++k) s.fullyOccluded.push_back(r.irange(0, zones - 1));
            for (int c = 0; c < r.irange(0, 3); ++c) { std::vector<int> combo; for (int k = 0; k < r.irange(1, zones); ++k) combo.push_back(r.irange(0, zones - 1)); s.combos.push_back(combo); }
            for (int k = 0; k < r.irange(0, 2); ++k) s.zonesThisOccludes.push_back(r.irange(0, zones - 1));
        }
        s.layer = r.irange(0, 6);
        const int psdCount = r.irange(1, 3);
        for (int p = 0; p < psdCount; ++p)
        {
            PsdSpec ps;
            ps.shader = "shader/synthetic_" + std::to_string(r.irange(0, 3)) + ".sht";
            const int vertexCount = r.irange(3, 20);
            for (int v = 0; v < vertexCount; ++v)
            {
                ps.positionIndices.push_back(r.irange(0, positionCount - 1));
                ps.normalIndices.push_back(r.irange(0, normalCount - 1));
            }
            if (r.coin()) ps.normalIndices.clear();
            if (!s.dot3.empty() && r.coin()) for (int v = 0; v < vertexCount; ++v) ps.dot3Indices.push_back(r.irange(0, static_cast<int>(s.dot3.size()) - 1));
            if (r.coin()) for (int v = 0; v < vertexCount; ++v) ps.colors.push_back(r.next());
            const int sets = r.irange(0, 2);
            for (int k = 0; k < sets; ++k)
            {
                const int dim = r.irange(1, 3);
                ps.tcDims.push_back(dim);
                std::vector<float> d; for (int v = 0; v < vertexCount * dim; ++v) d.push_back(r.range(0, 1));
                ps.tcData.push_back(d);
            }
            const int primCount = r.irange(1, 3);
            for (int k = 0; k < primCount; ++k)
            {
                PrimSpec prim;
                prim.occluded = !s.combos.empty() && r.coin();
                const int tris = r.irange(1, 12);
                for (int t = 0; t < tris; ++t)
                {
                    std::array<int, 3> tri = { r.irange(0, vertexCount - 1), r.irange(0, vertexCount - 1), r.irange(0, vertexCount - 1) };
                    prim.tris.push_back(tri);
                    prim.combos.push_back(r.irange(-1, static_cast<int>(s.combos.size()) - 1));
                }
                ps.prims.push_back(prim);
            }
            s.psds.push_back(ps);
        }
        if (r.coin())
        {
            MgnSpec::Tr t; t.name = "texturerenderer/test.trt";
            for (int k = 0; k < r.irange(1, 3); ++k) t.entries.push_back(std::make_pair(r.irange(0, psdCount - 1), r.coin() ? 0x4d41494eu : 0x4d41534bu));
            s.textureRenderers.push_back(t);
        }
        return s;
    }
}

#endif
