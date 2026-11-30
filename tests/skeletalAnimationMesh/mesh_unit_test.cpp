// mesh_unit_test -- behavioural tests of the skeletal mesh generator library on SYNTHETIC files.
//
// The synthetic IFF files are produced by SyntheticMeshes.h from structured specifications written independently of the loaders (the spec is the oracle);
// expected values of the small hand-checkable cases are computed by hand in the comments.
#include "BoxExtent.h"
#include "MeshConstructionHelper.h"
#include "MeshGeneratorTemplate.h"
#include "OcclusionZoneSet.h"
#include "PerThreadData.h"
#include "SkeletalAnimation.h"
#include "SkeletalAnimationCommon.h"
#include "SkeletalMeshGenerator.h"
#include "SkeletalMeshGeneratorTemplate.h"
#include "SoftwareBlendSkinning.h"
#include "SyntheticMeshes.h"
#include "IndexedTriangleList.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/VertexBufferFormat.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_THROWS(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const SkeletalAnimationError &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected SkeletalAnimationError containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

typedef SkeletalMeshGeneratorTemplate SMGT;
using namespace SynthMesh;

static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end()) return false;
    bytes = it->second;
    return true;
}

static bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }
static bool sameVec(const Vector &a, const Vector &b) { return sameBits(a.x, b.x) && sameBits(a.y, b.y) && sameBits(a.z, b.z); }

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
// loaders against the spec
// ------------------------------------------------------------------------------------------------------------------------------------------------------------
static bool zeroArea(const Vector &v0, const Vector &v1, const Vector &v2)
{
    // The original tests the cross product (v0 - v2) x (v1 - v0) for EXACT zero, evaluated with a.x / a.y rounded to float and b = v1 - v0 unrounded:
    // it is exactly zero when v0 == v1 (b = 0) or v0 == v2 (a = 0).  v1 == v2 leaves a rounding residue and the triangle survives.
    return sameVec(v0, v1) || sameVec(v0, v2);
}

static void compareToSpec(const MgnSpec &s, const SMGT &t, bool allowZeroAreaDrops)
{
    CHECK(t.isLoaded());
    CHECK(t.getLoadedVersion() == TAG_STR(vtag(s.version)));
    CHECK(t.getMaxTransformsPerVertex() == s.maxTransformsPerVertex);
    CHECK(t.getMaxTransformsPerShader() == s.maxTransformsPerShader);
    CHECK(t.getReferencedSkeletonTemplateCount() == static_cast<int>(s.skeletons.size()));
    for (size_t i = 0; i < s.skeletons.size(); ++i)
        CHECK(t.getReferencedSkeletonTemplateName(static_cast<int>(i)) == CrcLowerString(s.skeletons[i].c_str()));
    CHECK(t.getTransformNames().size() == s.transforms.size());
    for (size_t i = 0; i < s.transforms.size() && i < t.getTransformNames().size(); ++i)
        CHECK(t.getTransformNames()[i] == CrcLowerString(s.transforms[i].c_str()));
    CHECK(t.getPositions().size() == s.positions.size());
    for (size_t i = 0; i < s.positions.size() && i < t.getPositions().size(); ++i)
        CHECK(sameVec(t.getPositions()[i], s.positions[i]));
    CHECK(t.getTransformWeightCounts().size() == s.weights.size());
    size_t at = 0;
    for (size_t i = 0; i < s.weights.size() && i < t.getTransformWeightCounts().size(); ++i)
    {
        CHECK(t.getTransformWeightCounts()[i] == static_cast<int>(s.weights[i].size()));
        for (size_t k = 0; k < s.weights[i].size(); ++k, ++at)
            if (at < t.getTransformWeightData().size())
            {
                CHECK(t.getTransformWeightData()[at].m_transformIndex == s.weights[i][k].first);
                CHECK(sameBits(t.getTransformWeightData()[at].m_transformWeight, s.weights[i][k].second));
            }
    }
    CHECK(t.getNormals().size() == s.normals.size());
    for (size_t i = 0; i < s.normals.size() && i < t.getNormals().size(); ++i)
        CHECK(sameVec(t.getNormals()[i], s.normals[i]));
    CHECK(t.getOcclusionLayer() == s.layer);

    // dot3 vectors exist only in 0004 (and when the DOT3 graphics option is on: the default)
    if (s.version >= 4 && !s.dot3.empty())
    {
        CHECK(t.getDot3Vectors() != nullptr);
        if (t.getDot3Vectors())
        {
            CHECK(t.getDot3Vectors()->size() == s.dot3.size());
            for (size_t i = 0; i < s.dot3.size() && i < t.getDot3Vectors()->size(); ++i)
            {
                CHECK(sameVec((*t.getDot3Vectors())[i].m_dot3Vector, s.dot3[i].v));
                CHECK(sameBits((*t.getDot3Vectors())[i].m_flipState, s.dot3[i].flip));
            }
        }
    }
    else
        CHECK(t.getDot3Vectors() == nullptr);

    // hardpoints (0003 / 0004)
    const size_t nStatic = s.version >= 3 ? s.staticHardpoints.size() : 0, nDyn = s.version >= 3 ? s.dynamicHardpoints.size() : 0;
    CHECK(t.getStaticHardpointCount() == nStatic);
    CHECK(t.getDynamicHardpointCount() == nDyn);
    for (size_t i = 0; i < nStatic && i < t.getStaticHardpointCount(); ++i)
    {
        const SMGT::Hardpoint &h = t.getStaticHardpoint(i);
        CHECK(h.getHardpointName() == CrcLowerString(s.staticHardpoints[i].name.c_str()));
        CHECK(h.getParentName() == CrcLowerString(s.staticHardpoints[i].parent.c_str()));
        CHECK(sameVec(h.getPosition(), s.staticHardpoints[i].position));
        CHECK(h.getRotation() == s.staticHardpoints[i].rotation);
    }
    for (size_t i = 0; i < nDyn && i < t.getDynamicHardpointCount(); ++i)
    {
        const SMGT::Hardpoint &h = t.getDynamicHardpoint(i);
        CHECK(h.getHardpointName() == CrcLowerString(s.dynamicHardpoints[i].name.c_str()));
        CHECK(sameVec(h.getPosition(), s.dynamicHardpoints[i].position));
    }

    // blend targets
    CHECK(t.getBlendTargetCount() == s.blends.size());
    CHECK(t.getBlendVariableCount() == static_cast<int>(s.blends.size()));
    for (size_t b = 0; b < s.blends.size() && b < t.getBlendTargetCount(); ++b)
    {
        const SMGT::BlendTarget &bt = t.getBlendTarget(b);
        CHECK(bt.getCustomizationVariablePathName() == "/shared_owner/" + s.blends[b].name);
        CHECK(t.getBlendVariableName(static_cast<int>(b)) == "/shared_owner/" + s.blends[b].name);
        CHECK(bt.getPositions().size() == s.blends[b].positions.size());
        for (size_t k = 0; k < s.blends[b].positions.size() && k < bt.getPositions().size(); ++k)
        {
            CHECK(bt.getPositions()[k].m_index == s.blends[b].positions[k].first);
            CHECK(sameVec(bt.getPositions()[k].m_deltaVector, s.blends[b].positions[k].second));
        }
        CHECK(bt.getNormals().size() == s.blends[b].normals.size());
        const size_t expectDot3 = s.version >= 4 ? s.blends[b].dot3.size() : 0;
        CHECK(bt.getDot3Vectors().size() == expectDot3);
        const size_t expectHp = s.version >= 3 ? s.blends[b].hardpoints.size() : 0;
        CHECK(bt.getHardpointTargetCount() == expectHp);
        for (size_t k = 0; k < expectHp && k < bt.getHardpointTargetCount(); ++k)
        {
            CHECK(bt.getHardpointTarget(k).m_dynamicHardpointIndex == s.blends[b].hardpoints[k].index);
            CHECK(sameVec(bt.getHardpointTarget(k).m_deltaPosition, s.blends[b].hardpoints[k].position));
            CHECK(bt.getHardpointTarget(k).m_deltaRotation == s.blends[b].hardpoints[k].rotation);
        }
    }

    // occlusion zones: ids come from the process wide registry, names must round trip
    CHECK(t.getFullyOccludedZoneCombination() != nullptr || !s.hasFullyOccluded);
    if (s.hasFullyOccluded && t.getFullyOccludedZoneCombination())
    {
        CHECK(t.getFullyOccludedZoneCombination()->size() == s.fullyOccluded.size());
        for (size_t i = 0; i < s.fullyOccluded.size() && i < t.getFullyOccludedZoneCombination()->size(); ++i)
            CHECK(OcclusionZoneSet::getOcclusionZoneName((*t.getFullyOccludedZoneCombination())[i]) == CrcLowerString(s.zoneNames[static_cast<size_t>(s.fullyOccluded[i])].c_str()));
    }
    CHECK(t.getOcclusionZoneCombinations().size() == s.combos.size());
    for (size_t c = 0; c < s.combos.size() && c < t.getOcclusionZoneCombinations().size(); ++c)
    {
        CHECK(t.getOcclusionZoneCombinations()[c].size() == s.combos[c].size());
        for (size_t i = 0; i < s.combos[c].size() && i < t.getOcclusionZoneCombinations()[c].size(); ++i)
            CHECK(OcclusionZoneSet::getOcclusionZoneName(t.getOcclusionZoneCombinations()[c][i]) == CrcLowerString(s.zoneNames[static_cast<size_t>(s.combos[c][i])].c_str()));
    }
    CHECK(t.getZonesThisOccludes().size() == s.zonesThisOccludes.size());

    // per shader data
    CHECK(t.getPerShaderDataCount() == s.psds.size());
    int expectedZeroArea = 0;
    bool zeroAreaIndeterminate = false;
    for (size_t p = 0; p < s.psds.size() && p < t.getPerShaderDataCount(); ++p)
    {
        const SMGT::PerShaderData &psd = t.getPerShaderData(p);
        const PsdSpec &ps = s.psds[p];
        CHECK(psd.getShaderTemplateName() == ps.shader);
        CHECK(psd.getVertexCount() == static_cast<int>(ps.positionIndices.size()));
        CHECK(psd.getPositionIndices() == ps.positionIndices);
        CHECK(psd.getNormalIndices() == ps.normalIndices);
        if (s.version >= 4) CHECK(psd.getDot3VectorIndices() == ps.dot3Indices);
        else CHECK(psd.getDot3VectorIndices().empty());
        CHECK(psd.getDiffuseColors().size() == ps.colors.size());
        for (size_t i = 0; i < ps.colors.size() && i < psd.getDiffuseColors().size(); ++i)
            CHECK(psd.getDiffuseColors()[i].getArgb() == ps.colors[i]);
        CHECK(psd.getTextureCoordinateSetDimensionality() == ps.tcDims);
        CHECK(psd.getTextureCoordinateSetData() == ps.tcData);
        CHECK(psd.getDrawPrimitiveCount() == ps.prims.size());
        for (size_t k = 0; k < ps.prims.size() && k < psd.getDrawPrimitiveCount(); ++k)
        {
            const PrimSpec &prim = ps.prims[k];
            std::vector<int> expected;
            int kept = 0;
            bool indeterminate = false;
            for (size_t i = 0; i < prim.tris.size(); ++i)
            {
                const Vector &v0 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][0])])];
                const Vector &v1 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][1])])];
                const Vector &v2 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][2])])];
                if (allowZeroAreaDrops && zeroArea(v0, v1, v2)) { ++expectedZeroArea; continue; }
                if (allowZeroAreaDrops && sameVec(v1, v2)) indeterminate = true;      // survives or not depending on float rounding residue of the cross product
                ++kept;
                if (prim.occluded) expected.push_back(prim.combos[i]);
                expected.push_back(prim.tris[i][0]); expected.push_back(prim.tris[i][1]); expected.push_back(prim.tris[i][2]);
            }
            if (indeterminate) { zeroAreaIndeterminate = true; continue; }
            if (psd.getDrawPrimitive(k).getIndices() != expected) { static int shown = 0; if (shown++ < 3) std::printf("  prim mismatch v%d: spec tris %zu occluded %d expected %zu ints got %zu ints (kept %d got tri %d)\n", s.version, prim.tris.size(), (int)prim.occluded, expected.size(), psd.getDrawPrimitive(k).getIndices().size(), kept, psd.getDrawPrimitive(k).getTriangleCount());
                for (size_t i = 0; i < prim.tris.size() && shown <= 1; ++i)
                {
                    const Vector &v0 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][0])])];
                    const Vector &v1 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][1])])];
                    const Vector &v2 = s.positions[static_cast<size_t>(ps.positionIndices[static_cast<size_t>(prim.tris[i][2])])];
                    std::printf("    tri %zu (%d %d %d) pos idx (%d %d %d) oracleZero=%d v0=(%g %g %g) v1=(%g %g %g) v2=(%g %g %g)\n", i, prim.tris[i][0], prim.tris[i][1], prim.tris[i][2],
                                ps.positionIndices[static_cast<size_t>(prim.tris[i][0])], ps.positionIndices[static_cast<size_t>(prim.tris[i][1])], ps.positionIndices[static_cast<size_t>(prim.tris[i][2])],
                                (int)zeroArea(v0, v1, v2), v0.x, v0.y, v0.z, v1.x, v1.y, v1.z, v2.x, v2.y, v2.z);
                }
            }
            CHECK(psd.getDrawPrimitive(k).getIndices() == expected);
            CHECK(psd.getDrawPrimitive(k).getTriangleCount() == kept);
        }
    }
    if (allowZeroAreaDrops && !zeroAreaIndeterminate) CHECK(t.getZeroAreaTriangleCount() == expectedZeroArea);

    // texture renderers
    CHECK(t.getTextureRendererHeaderCount() == s.textureRenderers.size());
    for (size_t i = 0; i < s.textureRenderers.size() && i < t.getTextureRendererHeaderCount(); ++i)
    {
        CHECK(t.getTextureRendererHeader(i).m_textureRendererTemplateName == CrcLowerString(s.textureRenderers[i].name.c_str()));
        CHECK(t.getTextureRendererHeader(i).m_entryCount == static_cast<int>(s.textureRenderers[i].entries.size()));
    }
}

static void testLoadersAgainstSpec()
{
    Rng rng(0xabcdef12345ull);
    for (int version = 2; version <= 4; ++version)
        for (int iter = 0; iter < 120; ++iter)
        {
            const MgnSpec spec = randomMgn(rng, version);
            const std::vector<uint8_t> bytes = buildMgn(spec);
            Iff iff(bytes);
            std::unique_ptr<SMGT> t(new SMGT(&iff, PersistentCrcString("synthetic.mgn", true)));
            compareToSpec(spec, *t, true);
        }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
static void testZeroAreaTriangles()
{
    // v0 == v1: coincident -> zero area; v0 v1 v2 collinear (0,0,0) (1,0,0) (2,0,0) -> cross product exactly zero too
    MgnSpec s;
    s.version = 4;
    s.transforms.push_back("root");
    s.skeletons.push_back("skeleton.skt");
    s.positions = { Vector(0, 0, 0), Vector(1, 0, 0), Vector(2, 0, 0), Vector(0, 1, 0), Vector(0, 0, 0) };
    for (size_t i = 0; i < s.positions.size(); ++i) s.weights.push_back(std::vector<std::pair<int, float> >(1, std::make_pair(0, 1.0f)));
    s.normals = { Vector(0, 0, 1) };
    PsdSpec p;
    p.shader = "shader/x.sht";
    p.positionIndices = { 0, 1, 2, 3, 4 };
    PrimSpec prim;
    prim.tris = { { {0, 1, 2} },     // collinear -> dropped
                  { {0, 1, 3} },     // fine
                  { {0, 4, 3} },     // coincident vertex positions (0 and 4) -> dropped
                  { {1, 3, 4} } };   // fine
    p.prims.push_back(prim);
    s.psds.push_back(p);
    const std::vector<uint8_t> bytes = buildMgn(s);
    Iff iff(bytes);
    SMGT t(&iff, PersistentCrcString("zero.mgn", true));
    CHECK(t.getZeroAreaTriangleCount() == 2);
    CHECK(t.getPerShaderData(0).getDrawPrimitive(0).getTriangleCount() == 2);
    const std::vector<int> expected = { 0, 1, 3, 1, 3, 4 };
    CHECK(t.getPerShaderData(0).getDrawPrimitive(0).getIndices() == expected);
}

static void testLoaderErrors()
{
    // unsupported SKMG version
    {
        IffBuilder w; w.beginForm("SKMG"); w.beginForm("0001"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(SMGT(&iff, PersistentCrcString("v1.mgn", true)), "Unsupported SkeletalMeshGeneratorTemplate version [0001]");
    }
    // unsupported draw primitive
    {
        Rng rng(77);
        MgnSpec spec = randomMgn(rng, 4);
        std::vector<uint8_t> bytes = buildMgn(spec);
        for (size_t i = 0; i + 4 < bytes.size(); ++i)
            if (!std::memcmp(&bytes[i], "ITL ", 4)) { std::memcpy(&bytes[i], "XTL ", 4); break; }
        Iff iff(bytes);
        CHECK_THROWS(SMGT(&iff, PersistentCrcString("badprim.mgn", true)), "unsupported draw primitive [XTL ]");
    }
    // trailing unread bytes in a chunk are an error (full consumption is part of the contract)
    {
        Rng rng(78);
        MgnSpec spec = randomMgn(rng, 3);
        std::vector<uint8_t> bytes = buildMgn(spec);
        // enlarge the SKTM chunk payload by 1 byte without changing its content: find 'SKTM', bump its size, insert a byte, fix the enclosing form sizes
        size_t at = 0;
        for (size_t i = 0; i + 4 < bytes.size(); ++i) if (!std::memcmp(&bytes[i], "SKTM", 4)) { at = i; break; }
        const size_t chunkSize = (size_t(bytes[at + 4]) << 24) | (size_t(bytes[at + 5]) << 16) | (size_t(bytes[at + 6]) << 8) | bytes[at + 7];
        bytes.insert(bytes.begin() + static_cast<long>(at + 8 + chunkSize), 0x41);
        auto bump = [&bytes](size_t sizeAt) { for (int k = 3; k >= 0; --k) { if (++bytes[sizeAt + static_cast<size_t>(k)] != 0) break; } };
        bump(at + 4);
        bump(4); bump(16);       // the two enclosing FORMs (SKMG, 0003)
        Iff iff(bytes);
        bool threw = false;
        try { SMGT t(&iff, PersistentCrcString("trail.mgn", true)); } catch (const std::exception &) { threw = true; }
        CHECK(threw);
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
static void testOcclusionZoneSet()
{
    OcclusionZoneSet::CrcLowerStringVector names;
    names.push_back(std::make_shared<CrcLowerString>("uz_alpha"));
    names.push_back(std::make_shared<CrcLowerString>("uz_beta"));
    names.push_back(std::make_shared<CrcLowerString>("uz_alpha"));      // duplicate inside one call: the lookup sees only earlier calls
    std::vector<int> ids;
    const int before = OcclusionZoneSet::getRegisteredZoneCount();
    OcclusionZoneSet::registerOcclusionZones(names, ids);
    CHECK(ids.size() == 3);
    CHECK(ids[0] == before && ids[1] == before + 1 && ids[2] == before + 2);
    CHECK(OcclusionZoneSet::getRegisteredZoneCount() == before + 3);
    // second call: known names resolve to the first id registered under the name
    OcclusionZoneSet::CrcLowerStringVector again;
    again.push_back(std::make_shared<CrcLowerString>("uz_beta"));
    again.push_back(std::make_shared<CrcLowerString>("UZ_Gamma"));
    std::vector<int> ids2;
    OcclusionZoneSet::registerOcclusionZones(again, ids2);
    CHECK(ids2[0] == ids[1]);
    CHECK(ids2[1] == before + 3);
    CHECK(OcclusionZoneSet::getOcclusionZoneName(ids2[1]) == CrcLowerString("uz_gamma"));

    OcclusionZoneSet a, b;
    a.addZone(3); a.addZone(5); a.addZone(3);
    CHECK(a.size() == 2 && a.hasZone(3) && a.hasZone(5) && !a.hasZone(4));
    b.addZone(5);
    CHECK(a.allZonesPresent(b));
    b.addZone(9);
    CHECK(!a.allZonesPresent(b));
    a.insertSet(b);
    CHECK(a.allZonesPresent(b) && a.size() == 3);
    CHECK(a.allZonesPresent(std::vector<int>({3, 9})));
    CHECK(!a.allZonesPresent(std::vector<int>({3, 4})));
    CHECK(a.allZonesPresent(std::vector<int>()));              // the empty set is present in everything
    a.clear();
    CHECK(a.size() == 0 && !a.hasZone(3));
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
static void testBlendWeightRule()
{
    // value * 0.003921569f (x87): the stored float is rounded, the first threshold test uses the UNROUNDED product against +0.009f, the second the stored float
    // against -0.009f.  0 and 1 are below the threshold (1 * 0.00392 < 0.009), 3 (0.01176) is above; negative values never occur in data but follow the rule.
    float w = -1.0f;
    CHECK(!SMGT::computeBlendWeight(0, w) && w == 0.0f);
    CHECK(!SMGT::computeBlendWeight(1, w));
    CHECK(!SMGT::computeBlendWeight(2, w));         // 0.00784 < 0.009
    CHECK(SMGT::computeBlendWeight(3, w));          // 0.01176
    CHECK(SMGT::computeBlendWeight(255, w));
    CHECK(w > 0.9999999f && w < 1.0000001f);
    CHECK(SMGT::computeBlendWeight(-3, w) && w < 0.0f);
    CHECK(!SMGT::computeBlendWeight(-2, w));
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
static void testMeshConstructionHelper()
{
    MeshConstructionHelper mch;
    int firstPos = -1; Vector *pos = nullptr;
    mch.allocatePositionBuffer(3, &firstPos, &pos);
    CHECK(firstPos == 0 && pos);
    pos[0] = Vector(1, 2, 3); pos[1] = Vector(4, 5, 6); pos[2] = Vector(7, 8, 9);
    mch.addPositionWeight(0, 5, 0.25f); mch.addPositionWeight(0, 6, 0.75f);
    mch.addPositionWeight(1, 7, 1.0f);
    mch.addPositionWeight(2, 8, 1.0f);
    int firstNrm = -1; Vector *nrm = nullptr;
    mch.allocateNormalBuffer(2, &firstNrm, &nrm);
    nrm[0] = Vector(0, 0, 1); nrm[1] = Vector(0, 1, 0);

    MeshConstructionHelper::PerShaderData *b = mch.addShaderTemplate("shader/b.sht");
    MeshConstructionHelper::PerShaderData *a = mch.addShaderTemplate("shader/a.sht");
    CHECK(mch.addShaderTemplate("SHADER\\B.SHT") == b);            // names are normalised keys
    mch.setVertexFormat(a, MeshConstructionHelper::SVF_xyz | MeshConstructionHelper::SVF_normal);
    mch.setTextureCoordinateSetCount(a, 2);
    mch.setTextureCoordinateDimensionality(a, 1, 4);
    CHECK(mch.getTextureCoordinateSets(a) == 2 && mch.getTextureCoordinateDimensionality(a, 0) == 2 && mch.getTextureCoordinateDimensionality(a, 1) == 4);
    for (int i = 0; i < 4; ++i)
    {
        mch.addVertexPosition(a, i % 3);
        mch.setVertexNormal(a, i, i % 2);
        mch.setTextureCoordinates(a, i, 0, 0.1f * static_cast<float>(i), 0.2f);
        mch.setTextureCoordinates(a, i, 1, 1.0f, 2.0f, 3.0f, static_cast<float>(i));
    }
    CHECK(mch.getNextNewVertexIndex(a) == 4);
    mch.setVertexFormat(b, MeshConstructionHelper::SVF_xyz);
    mch.addVertexPosition(b, 2);
    mch.addVertexPosition(b, 1);
    // shader a: one list with triangle (0,1,2) + one with (1,2,3) -> vertex 0..3 all used; shader b: nothing referenced -> dropped from the output
    MeshConstructionHelper::TriListHeader &tl = mch.addTriList(a);
    mch.addTriListTri(a, tl, 0, 1, 2);
    MeshConstructionHelper::TriListHeader &tl2 = mch.addTriList(a);
    mch.addTriListTri(a, tl2, 1, 2, 3);
    MeshConstructionHelper::PerTextureRendererData *ptrd = mch.addTextureRendererTemplate(CrcLowerString("tr/one.trt"));
    mch.addAffectedShaderTemplate(ptrd, 0x4d41494e, a);
    mch.addAffectedShaderTemplate(ptrd, 0x4d41494e, a);            // duplicate pair is ignored
    mch.addAffectedShaderTemplate(ptrd, 0x4d41494e, b);            // b is dropped -> dropped from the renderer too
    mch.prepareForReading();
    CHECK(mch.getShaderCount() == 1);
    CHECK(mch.getPerShaderData(0) == a);
    CHECK(mch.getVertexCount(a) == 4 && mch.getNumberOfWeightedPrimitiveIndices(a) == 6);
    CHECK(mch.getNumberOfTransformWeightPairs(a) == 2 + 1 + 2 + 1);       // vertices use positions 0, 1, 2, 0
    CHECK(mch.getTriListCount(a) == 2);
    int i0, i1, i2;
    mch.getTriListTriangle(a, mch.getTriList(a, 1), 0, i0, i1, i2);
    CHECK(i0 == 1 && i1 == 2 && i2 == 3);
    const MeshConstructionHelper::VertexData &v3 = mch.getVertexData(a, 3);
    CHECK(sameVec(mch.getPosition(v3), Vector(1, 2, 3)));
    CHECK(mch.getVertexTransformCount(v3) == 2);
    CHECK(mch.getVertexTransformData(v3, 1).m_transformIndex == 6);
    float t0, t1, t2, t3;
    mch.getTextureCoordinates(a, v3, 1, t0, t1, t2, t3);
    CHECK(t0 == 1.0f && t1 == 2.0f && t2 == 3.0f && t3 == 3.0f);
    CHECK(mch.getTextureRendererCount() == 1);
    const MeshConstructionHelper::PerTextureRendererData *rd = mch.getPerTextureRendererData(0);
    CHECK(rd == ptrd && mch.getAffectedShaderCount(rd) == 1);
    int shaderIndex = -1; Tag tag = 0;
    mch.getAffectedShaderData(rd, 0, &shaderIndex, &tag);
    CHECK(shaderIndex == 0 && tag == 0x4d41494e);

    // SoftwareBlend::Mesh from this data
    SoftwareBlend::Mesh m;
    CHECK(m.build(mch, 0, false));
    CHECK(m.vertexCount == 4 && m.hasDot3Vector && m.dot3TextureCoordinateSetIndex == 1 && !m.hasArgb);
    CHECK(m.sourceVectors.size() == 4 && m.sourceDot3Vectors.size() == 4 && m.extraTransformData.size() == 2);       // vertices 0 and 3 have a second weighted transform
    CHECK(m.sourceVectors[3].m_extraTransformDataCount == 1 && m.sourceVectors[0].m_firstTransformData.m_transformIndex == 5);
    CHECK(m.sourceDot3Vectors[2].m_flipState == 2.0f);
    CHECK(m.constantTextureCoordinateSets.size() == 1 && m.constantTextureCoordinateSets[0].dimensionality == 2);
    CHECK(m.renderCommands.size() == 2 && !m.renderCommands[0].isTriStrip && m.renderCommands[0].primitiveCount == 1);
    const uint16_t expectedIndices[6] = { 0, 1, 2, 1, 2, 3 };
    CHECK(m.indices.size() == 6 && !std::memcmp(m.indices.data(), expectedIndices, sizeof(expectedIndices)));
    SoftwareBlend::Mesh single;
    CHECK(single.build(mch, 0, true) && single.dot3TextureCoordinateSetIndex == 0);

    mch.clearAllData();
    CHECK(mch.getShaderCount() == 0 && mch.getPositionCount() == 0);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
// skinning against straightforward reference arithmetic on exactly representable data
static void testSkinningKernels()
{
    // two transforms: T0 = translate (1, 2, 3), T1 = rotate 90 degrees about z (x -> y, y -> -x) then translate (0, 0, 10)
    PoseModelTransform xf[2];
    xf[0].makeIdentity();
    xf[0].matrix[3][0] = 1.0f; xf[0].matrix[3][1] = 2.0f; xf[0].matrix[3][2] = 3.0f;
    xf[1].makeIdentity();
    xf[1].matrix[0][0] = 0.0f; xf[1].matrix[0][1] = 1.0f;       // column 0 = (0, 1, 0)
    xf[1].matrix[1][0] = -1.0f; xf[1].matrix[1][1] = 0.0f;      // column 1 = (-1, 0, 0)
    xf[1].matrix[3][2] = 10.0f;

    SoftwareBlend::SourceVertex sv[2];
    std::memset(sv, 0, sizeof(sv));
    sv[0].m_firstTransformData.m_transformIndex = 0; sv[0].m_firstTransformData.m_transformWeight = 1.0f;
    sv[0].m_position = Vector(1, 0, 0); sv[0].m_normal = Vector(0, 0, 1);
    sv[1].m_firstTransformData.m_transformIndex = 1; sv[1].m_firstTransformData.m_transformWeight = 0.5f;
    sv[1].m_extraTransformDataCount = 1;
    sv[1].m_position = Vector(2, 0, 0); sv[1].m_normal = Vector(1, 0, 0);
    SoftwareBlend::TransformData extra[1];
    extra[0].m_transformIndex = 0; extra[0].m_transformWeight = 0.5f;

    // vertex 0: (1,0,0) + (1,2,3) = (2,2,3), normal (0,0,1) unchanged.
    // vertex 1: T1(2,0,0) = (0,2,10) * 0.5 = (0,1,5); T0(2,0,0) = (3,2,3) * 0.5 = (1.5,1,1.5); sum = (1.5, 2, 6.5).  normal: T1.rotate(1,0,0) = (0,1,0) * 0.5 + (1,0,0) * 0.5 = (0.5, 0.5, 0).
    std::vector<uint8_t> hardX87(2 * 24), hardSse(2 * 24);
    SoftwareBlend::Bounds bx = SoftwareBlend::skinHard(2, sv, nullptr, xf, 24, hardX87.data(), nullptr, false);
    SoftwareBlend::Bounds bs = SoftwareBlend::skinHard(2, sv, nullptr, xf, 24, hardSse.data(), nullptr, true);
    CHECK(hardX87 == hardSse);
    const float *h = reinterpret_cast<const float *>(hardX87.data());
    // hard skinning uses only the first transform and ignores the weight
    CHECK(h[0] == 2.0f && h[1] == 2.0f && h[2] == 3.0f && h[3] == 0.0f && h[4] == 0.0f && h[5] == 1.0f);
    CHECK(h[6] == 0.0f && h[7] == 2.0f && h[8] == 10.0f && h[9] == 0.0f && h[10] == 1.0f && h[11] == 0.0f);
    CHECK(bx.min.x == 0.0f && bx.min.y == 2.0f && bx.min.z == 3.0f && bx.max.x == 2.0f && bx.max.y == 2.0f && bx.max.z == 10.0f);
    CHECK(bx.center.x == 1.0f && bx.center.y == 2.0f && bx.center.z == 6.5f);
    CHECK(bx.radius == std::sqrt(4.0f + 0.0f + 49.0f) * 0.5f);
    CHECK(bs.radius == bx.radius && bs.center == bx.center);

    // soft skinning through a real vertex buffer
    VertexBufferFormat format;
    format.setPosition(true);
    format.setNormal(true);
    SystemVertexBuffer vb(format, 2);
    {
        VertexBufferWriteIterator it = vb.beginWriteOnly();
        BoxExtent extent;
        extent.setNegative();
        extent.updateMinAndMax(Vector(-100.0f, -100.0f, -100.0f));      // stale content: the function resets the extent itself (setNegative)
        SoftwareBlend::fillVertexBufferSoft(2, sv, extra, nullptr, 0, xf, it, &extent);
        VertexBufferReadIterator rit = vb.beginReadOnly();
        CHECK(sameVec(rit.getPosition(), Vector(2, 2, 3)) && sameVec(rit.getNormal(), Vector(0, 0, 1)));
        ++rit;
        CHECK(sameVec(rit.getPosition(), Vector(1.5f, 2.0f, 6.5f)) && sameVec(rit.getNormal(), Vector(0.5f, 0.5f, 0.0f)));
        CHECK(sameVec(extent.getMin(), Vector(1.5f, 2.0f, 6.5f)) && sameVec(extent.getMax(), Vector(1.5f, 2.0f, 6.5f)));      // only the odd vertex is added
        CHECK(sameVec(extent.getSphere().getCenter(), Vector(1.5f, 2.0f, 6.5f)) && extent.getSphere().getRadius() == 0.0f);   // calculateCenterAndRadius ran
    }
    Vector bmin, bmax;
    SoftwareBlend::calculateBoundingBox(2, sv, extra, xf, bmin, bmax);
    CHECK(sameVec(bmin, Vector(1.5f, 2.0f, 3.0f)) && sameVec(bmax, Vector(2.0f, 2.0f, 6.5f)));
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------
// registry, LOD templates, generator
struct FakeCustomization : CustomizationDataAccess
{
    std::map<std::string, int> values;
    std::vector<std::pair<ModificationListener, const void *> > listeners;
    int refs = 0;
    virtual bool findRangedIntVariable(const std::string &n, int *v) const { auto i = values.find(n); if (i == values.end()) return false; *v = i->second; return true; }
    virtual void addRangedIntVariable(const std::string &n, int v, int, int) { values[n] = v; }
    virtual bool hasVariable(const std::string &n) const { return values.count(n) != 0; }
    virtual void registerModificationListener(ModificationListener l, const void *c) { listeners.push_back(std::make_pair(l, c)); }
    virtual void deregisterModificationListener(ModificationListener l, const void *c)
    {
        for (size_t i = 0; i < listeners.size(); ++i) if (listeners[i].first == l && listeners[i].second == c) { listeners.erase(listeners.begin() + static_cast<long>(i)); return; }
    }
    virtual void fetch() { ++refs; }
    virtual void release() { --refs; }
    void set(const std::string &n, int v) { values[n] = v; auto copy = listeners; for (auto &l : copy) (*l.first)(*this, l.second); }
};

struct NameMap : TransformNameMap
{
    std::vector<PersistentCrcString *> names;
    ~NameMap() { for (auto *n : names) delete n; }
    virtual void findTransformIndex(CrcString const &name, int *idx, bool *found) const
    {
        for (size_t i = 0; i < names.size(); ++i) if (*names[i] == name) { *idx = static_cast<int>(i); *found = true; return; }
        *found = false;
    }
    virtual int getTransformIndex(CrcString const &name) const { int i = 0; bool f = false; findTransformIndex(name, &i, &f); return i; }
    virtual int getTransformCount() const { return static_cast<int>(names.size()); }
    virtual CrcString const &getTransformName(int index) const { return *names[static_cast<size_t>(index)]; }
};

struct CaptureSink : MeshShaderPrimitiveSink
{
    int calls = 0;
    std::vector<Vector> positions;
    std::vector<Vector> normals;
    virtual void addShaderPrimitives(int, CustomizationDataAccess *, const MeshConstructionHelper &mch)
    {
        ++calls;
        positions.clear(); normals.clear();
        for (size_t i = 0; i < mch.getPositionCount(); ++i) positions.push_back(mch.getPositionByIndex(i));
        for (size_t i = 0; i < mch.getNormalCount(); ++i) normals.push_back(mch.getNormalByIndex(i));
    }
};

static void testGeneratorPath()
{
    // a mesh with one blend target that moves position 0 by (+1,0,0) at full weight and normal 0 by (0,1,0)
    MgnSpec s;
    s.version = 3;
    s.transforms = { "root", "arm" };
    s.skeletons = { "appearance/skeleton_x.skt" };
    s.positions = { Vector(0, 0, 0), Vector(1, 1, 1), Vector(2, 0, 0) };
    s.weights = { { {0, 1.0f} }, { {0, 0.5f}, {1, 0.5f} }, { {1, 1.0f} } };
    s.normals = { Vector(0, 0, 1), Vector(1, 0, 0) };
    BlendSpec b; b.name = "height";
    b.positions.push_back(std::make_pair(0, Vector(1, 0, 0)));
    b.normals.push_back(std::make_pair(0, Vector(0, 1, 0)));
    s.blends.push_back(b);
    HardpointSpec hp; hp.name = "hp_head"; hp.parent = "root"; hp.rotation = Quaternion(1, 0, 0, 0); hp.position = Vector(0, 2, 0);
    s.staticHardpoints.push_back(hp);
    hp.name = "hp_dyn"; hp.position = Vector(1, 1, 1);
    s.dynamicHardpoints.push_back(hp);
    s.blends[0].hardpoints.push_back(BlendSpec::Hp{ 0, Vector(0, 0, 2), Quaternion(1, 0, 0, 0) });
    s.zoneNames = { "zone_a", "zone_b" };
    s.combos = { { 0 }, { 0, 1 } };
    s.zonesThisOccludes = { 1 };
    s.hasFullyOccluded = true; s.fullyOccluded = { 0, 1 };
    PsdSpec p; p.shader = "shader/body.sht"; p.positionIndices = { 0, 1, 2 }; p.normalIndices = { 0, 1, 0 };
    PrimSpec prim; prim.occluded = true; prim.tris = { { {0, 1, 2} } }; prim.combos = { 1 };
    p.prims.push_back(prim);
    s.psds.push_back(p);
    g_files["mesh/gen.mgn"] = buildMgn(s);

    const PersistentCrcString name("mesh/gen.mgn", true);
    const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(name);
    CHECK(mt != nullptr && mt->getReferenceCount() == 1);
    const MeshGeneratorTemplate *again = MeshGeneratorTemplateList::fetch(name);
    CHECK(again == mt && mt->getReferenceCount() == 2);                   // cache hit
    again->release();
    const SMGT *t = dynamic_cast<const SMGT *>(mt);
    CHECK(t != nullptr && t->getDetailCount() == 1);
    const BasicMeshGeneratorTemplate *basic = t->fetchBasicMeshGeneratorTemplate(0);
    CHECK(basic == t && t->getReferenceCount() == 2);
    basic->release();

    MeshGenerator *gen = t->createMeshGenerator();
    CHECK(gen && gen->isReadyForUse() && gen->getReferenceCount() == 1 && gen->getOcclusionLayer() == s.layer);
    FakeCustomization cd;
    t->addCustomizationVariables(cd);
    CHECK(cd.values.size() == 1 && cd.values.count("/shared_owner/height") == 1);
    gen->setCustomizationData(&cd);
    CHECK(cd.refs == 1 && cd.listeners.size() == 1);
    NameMap map;
    map.names.push_back(new PersistentCrcString("root", true));
    map.names.push_back(new PersistentCrcString("arm", true));

    CaptureSink sink;
    OcclusionZoneSet current, layer;
    gen->addShaderPrimitives(2, &cd, map, current, layer, sink);
    CHECK(sink.calls == 1 && sink.positions.size() == 3 && sameVec(sink.positions[0], Vector(0, 0, 0)));
    CHECK(layer.size() == 1);                                            // zonesThisOccludes
    cd.set("/shared_owner/height", 255);
    gen->addShaderPrimitives(2, &cd, map, current, layer, sink);
    CHECK(sink.calls == 2);
    CHECK(std::fabs(sink.positions[0].x - 1.0f) < 1e-6f && sink.positions[0].y == 0.0f && sink.positions[0].z == 0.0f);
    // normal 0 = (0,0,1) + 1.0 * (0,1,0) = (0,1,1), renormalised
    CHECK(std::fabs(sink.normals[0].y - 0.70710678f) < 1e-6f && std::fabs(sink.normals[0].z - 0.70710678f) < 1e-6f);
    // untouched normal 1
    CHECK(sameVec(sink.normals[1], Vector(1, 0, 0)));

    // hardpoints: static hardpoint is added unchanged, the dynamic one moved by weight * (0,0,2)
    struct Sink : SkeletonHardpointSink
    {
        std::vector<std::pair<std::string, Transform> > added;
        virtual void addHardpoint(const CrcLowerString &n, const CrcLowerString &, const Transform &t) { added.push_back(std::make_pair(std::string(n.getString()), t)); }
    } hsink;
    gen->applySkeletonModifications(hsink);
    CHECK(hsink.added.size() == 2 && hsink.added[0].first == "hp_head" && hsink.added[1].first == "hp_dyn");
    CHECK(hsink.added[0].second.getMatrix()[1][3] == 2.0f);
    CHECK(std::fabs(hsink.added[1].second.getMatrix()[2][3] - 3.0f) < 1e-5f);        // 1 + 2 * ~1

    // fully occluded zone combination: everything occluded -> no geometry
    OcclusionZoneSet blocked;
    for (int z : *t->getFullyOccludedZoneCombination()) blocked.addZone(z);
    const int callsBefore = sink.calls;
    sink.positions.clear();
    gen->addShaderPrimitives(2, &cd, map, blocked, layer, sink);
    CHECK(sink.calls == callsBefore + 1 && sink.positions.empty());

    // a transform the skeleton does not have: the mesh is skipped
    NameMap missing;
    missing.names.push_back(new PersistentCrcString("root", true));
    sink.positions.clear();
    gen->addShaderPrimitives(2, &cd, missing, current, layer, sink);
    CHECK(sink.positions.empty());

    gen->setCustomizationData(nullptr);
    CHECK(cd.refs == 0 && cd.listeners.empty());
    gen->release();
    mt->release();
    CHECK(MeshGeneratorTemplateList::getTrackedTemplateCount() == 0);
}

static void testLodTemplate()
{
    Rng rng(5);
    for (int i = 0; i < 3; ++i)
    {
        MgnSpec s = randomMgn(rng, 4);
        g_files["mesh/lod" + std::to_string(i) + ".mgn"] = buildMgn(s);
    }
    g_files["mesh/test.lmg"] = buildLmg({ "mesh/lod0.mgn", "mesh/lod1.mgn", "mesh/lod2.mgn" });
    const PersistentCrcString name("mesh/test.lmg", true);
    {
        const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(name);
        const LodMeshGeneratorTemplate *lod = dynamic_cast<const LodMeshGeneratorTemplate *>(mt);
        CHECK(lod && lod->getDetailCount() == 3);
        const BasicMeshGeneratorTemplate *d1 = lod->fetchBasicMeshGeneratorTemplate(1);
        CHECK(d1 && d1->getName() == PersistentCrcString("mesh/lod1.mgn", true));
        CHECK(d1->getReferenceCount() == 2);                              // list entry cached by the lod + the returned reference
        d1->release();
        lod->preloadAssets();
        lod->garbageCollect();
        CHECK(MeshGeneratorTemplateList::getTrackedTemplateCount() == 1 + 0);      // garbageCollect released the details
        mt->release();
        CHECK(MeshGeneratorTemplateList::getTrackedTemplateCount() == 0);
    }
    // skipL0: the first detail is not loaded; paths shift
    LodMeshGeneratorTemplate::setSkipL0ForTesting(true);
    {
        const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/test.lmg", true));
        const LodMeshGeneratorTemplate *lod = dynamic_cast<const LodMeshGeneratorTemplate *>(mt);
        CHECK(lod && lod->getPathNameCount() == 2 && lod->getDetailCount() == 2);
        CHECK(lod->getPathName(0) == CrcLowerString("mesh/lod1.mgn"));
        mt->release();
    }
    LodMeshGeneratorTemplate::setSkipL0ForTesting(false);
    // more than four details: getDetailCount clamps at 4
    g_files["mesh/five.lmg"] = buildLmg({ "mesh/lod0.mgn", "mesh/lod1.mgn", "mesh/lod2.mgn", "mesh/lod0.mgn", "mesh/lod1.mgn" });
    {
        const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/five.lmg", true));
        CHECK(mt && mt->getDetailCount() == 4);
        mt->release();
    }
    // missing file: Warning and a null result
    CHECK(MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/missing.mgn", true)) == nullptr);
    // a NAME chunk references a stand-alone file
    {
        IffBuilder w; w.beginChunk("NAME"); w.str("mesh/lod2.mgn"); w.endChunk();
        Iff iff(w.bytes());
        const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(iff);
        CHECK(mt && mt->getName() == PersistentCrcString("mesh/lod2.mgn", true));
        mt->release();
    }
    // an embedded template (no name) is not cached
    {
        Rng r2(9);
        const std::vector<uint8_t> bytes = buildMgn(randomMgn(r2, 2));
        Iff iff(bytes);
        const MeshGeneratorTemplate *mt = MeshGeneratorTemplateList::fetch(iff);
        CHECK(mt && mt->getReferenceCount() == 1 && MeshGeneratorTemplateList::getTrackedTemplateCount() == 0);
        mt->release();
    }
}

static void testFillIndexedTriangleList()
{
    MgnSpec s;
    s.version = 4;
    s.transforms = { "root" }; s.skeletons = { "x.skt" };
    s.positions = { Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, 1) };
    for (size_t i = 0; i < 4; ++i) s.weights.push_back({ {0, 1.0f} });
    s.normals = { Vector(0, 0, 1) };
    PsdSpec p; p.shader = "a.sht"; p.positionIndices = { 0, 1, 2, 3 };
    PrimSpec prim; prim.tris = { { {0, 1, 2} }, { {1, 2, 3} } };
    p.prims.push_back(prim);
    s.psds.push_back(p);
    const std::vector<uint8_t> bytes = buildMgn(s);
    Iff iff(bytes);
    SMGT t(&iff, PersistentCrcString("itl.mgn", true));
    IndexedTriangleList list;
    t.fillIndexedTriangleList(list);
    CHECK(list.getVertices().size() == 4);
    const std::vector<int32_t> expected = { 0, 1, 2, 1, 2, 3 };
    CHECK(list.getIndices() == expected);
}

int main(int argc, char **argv)
{
    PerThreadData::install();
    SkelIff::setFileReader(mapReader);
    OcclusionZoneSet::install();
    MeshGeneratorTemplateList::install();
    LodMeshGeneratorTemplate::install(false);
    SMGT::install();
    SkeletalMeshGenerator::install();
    SystemVertexBuffer::install();
    MeshAssetServices::fetchShaderTemplate = [](const char *) -> const ShaderTemplate * { return nullptr; };

    struct Named { const char *name; void (*fn)(); };
    const Named tests[] = {
        { "loaders", testLoadersAgainstSpec }, { "zeroArea", testZeroAreaTriangles }, { "errors", testLoaderErrors }, { "zones", testOcclusionZoneSet },
        { "blendWeight", testBlendWeightRule }, { "mch", testMeshConstructionHelper }, { "skinning", testSkinningKernels }, { "generator", testGeneratorPath },
        { "lod", testLodTemplate }, { "indexedTriangleList", testFillIndexedTriangleList } };
    for (const Named &t : tests)
    {
        if (argc > 1 && std::strcmp(argv[1], t.name) != 0)
            continue;
        std::printf("-- %s\n", t.name);
        std::fflush(stdout);
        t.fn();
        std::fflush(stdout);
    }

    std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
