// TerrainLoader.cpp -- .trn (FORM PTAT / STAT) parser. Every recognized form/chunk is consumed completely; anything else is
// recorded in ParseReport::unknown (and skipped) so the test can fail on it.
// confirmed by exact-size consumption over all 58 terrain/*.trn files.
#include "Terrain.h"
#include "Iff.h"
#include <cmath>
#include <stdexcept>

namespace swg { namespace terrain {

namespace {

struct ParseError : std::runtime_error { using std::runtime_error::runtime_error; };

#define T(s) TAG_STR(s)

} // namespace

class TerrainLoader
{
public:
    TerrainLoader(Iff &iff, ParseReport &rep, Terrain &t) : iff_(iff), rep_(rep), t_(t) {}

    void loadFile();
    std::unique_ptr<Layer> importLayer();            // after the Iff is open

private:
    Iff &iff_;
    ParseReport &rep_;
    Terrain &t_;
    std::vector<std::string> path_;

    // ---- plumbing ----
    std::string where() const
    {
        std::string s;
        for (auto &p : path_)
        {
            s += '/';
            s += p;
        }
        return s;
    }
    void note(const std::string &name) { rep_.seen[name]++; }   // census key = form/chunk name (+ version), independent of nesting
    void unknown(const std::string &msg) { rep_.unknown.push_back(where() + ": " + msg); }
    void tolerated(const std::string &msg) { rep_.tolerated.push_back(where() + ": " + msg); }
    void defect(const std::string &msg) { rep_.defects.push_back(where() + ": " + msg); }
    [[noreturn]] void fail(const std::string &msg) { throw ParseError(where() + ": " + msg); }

    // End of the current form's complete child blocks (a form can end in < 8 stray bytes in some files: see exitForm()).
    bool atEnd() { return iff_.atEndOfForm() || iff_.getNumberOfBlocksLeft() == 0; }
    bool curIsForm(Tag name) { return !atEnd() && iff_.isCurrentForm() && iff_.getCurrentName() == name; }
    bool curIsChunk(Tag name) { return !atEnd() && !iff_.isCurrentForm() && iff_.getCurrentName() == name; }

    void enterForm(Tag name)
    {
        if (!curIsForm(name)) fail(std::string("expected FORM ") + tagToString(name) + (atEnd() ? " but at end" : std::string(", found ") + (iff_.isCurrentForm() ? "FORM " : "chunk ") + tagToString(iff_.getCurrentName())));
        iff_.enterForm();
        path_.push_back(tagToString(name));
    }
    void exitForm()
    {
        while (!atEnd())
        {
            // The 2005 client's Iff::exitForm just jumps to the end of the form: leftover children are ignored.
            tolerated(std::string("ignored ") + (iff_.isCurrentForm() ? "FORM " : "chunk ") + tagToString(iff_.getCurrentName()));
            if (iff_.isCurrentForm())
            {
                iff_.enterForm();
                iff_.exitForm();
            }
            else
            {
                iff_.enterChunk();
                iff_.exitChunk();
            }
        }
        if (!iff_.atEndOfForm()) tolerated("stray trailing bytes (less than a block header) at end of form");
        iff_.exitForm();
        path_.pop_back();
    }
    void enterChunk(Tag name)
    {
        if (!curIsChunk(name)) fail(std::string("expected chunk ") + tagToString(name) + (atEnd() ? " but at end" : std::string(", found ") + (iff_.isCurrentForm() ? "FORM " : "chunk ") + tagToString(iff_.getCurrentName())));
        iff_.enterChunk();
        path_.push_back(tagToString(name));
    }
    void exitChunk()
    {
        // Iff::exitChunk likewise skips unread bytes.
        if (iff_.getChunkLengthLeft() != 0) tolerated(std::to_string(iff_.getChunkLengthLeft()) + " unread bytes in chunk");
        iff_.exitChunk();
        path_.pop_back();
    }
    void skipCurrent(const char *why)
    {
        unknown(std::string(why) + " " + (iff_.isCurrentForm() ? "FORM " : "chunk ") + tagToString(iff_.getCurrentName()));
        if (iff_.isCurrentForm())
        {
            iff_.enterForm();
            iff_.exitForm();
        }
        else
        {
            iff_.enterChunk();
            iff_.exitChunk();
        }
    }
    Tag versionTag()
    {
        if (atEnd() || !iff_.isCurrentForm()) fail("expected version form");
        return iff_.getCurrentName();
    }

    // chunk reading helpers
    float readFloat() { return iff_.read_float(); }
    int32_t readInt() { return iff_.read_int32(); }
    uint32_t readUint() { return iff_.read_uint32(); }
    bool readBool32() { return iff_.read_int32() != 0; }
    std::string readString() { return iff_.read_string(); }
    static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

    // ---- shared pieces ----
    void loadIhdr(ItemHeader &h);
    void loadGroups();
    void loadShaderGroup();
    void loadFloraGroup();
    void loadRadialGroup();
    void loadEnvironmentGroup();
    void loadFractalGroup();
    void loadBitmapGroup();
    void discardGroup(Tag name);
    void loadLayers();
    std::unique_ptr<Layer> loadLayer();
    void loadLayerItem(Layer &layer);
    bool loadBoundary(Layer &layer, Tag tag);
    bool loadFilter(Layer &layer, Tag tag);
    bool loadAffector(Layer &layer, Tag tag);
    void loadHeightData(HeightData &hd);
public:
    void loadMfrc(MultiFractal &mf);                 // public: loadMultiFractal() below
private:
    void loadBaked();
    void loadPtat();
    void loadStat();
    void loadPtatHeader(uint32_t version);

    template <class Fn> void withVersion(Tag item, const std::vector<Tag> &supported, Fn fn)
    {
        enterForm(item);
        const Tag v = versionTag();
        bool ok = false;
        for (Tag s2 : supported) ok = ok || s2 == v;
        if (!ok)
        {
            skipCurrent("unsupported version");
            exitForm();
            fail("unsupported version of " + tagToString(item) + ": " + tagToString(v));
        }
        enterForm(v);
        note(tagToString(item) + "/" + tagToString(v));
        if ((item == T("BREC") && v == T("0004")) || (item == T("BPOL") && v == T("0007"))) rep_.notInOriginalExe.push_back(tagToString(item) + "/" + tagToString(v));
        fn(v);
        exitForm();
        exitForm();
    }

    static void finishBoundary(Boundary &b);
    static void finishAffector(Affector &a);
    static void finishLayer(Layer &l, int depth);
};

// ======================================================================================================================
void TerrainLoader::loadIhdr(ItemHeader &h)
{
    enterForm(T("IHDR"));
    const Tag v = versionTag();
    if (v != T("0001") && v != T("0000")) fail("unsupported IHDR version " + tagToString(v));
    enterForm(v);
    note("IHDR/" + tagToString(v));
    enterChunk(T("DATA"));
    h.active = readBool32();
    h.name = readString();
    h.version = v == T("0001") ? 1 : 0;
    // unused tool color
    if (v == T("0000"))
    {
        iff_.read_uint8();
        iff_.read_uint8();
        iff_.read_uint8();
    }
    exitChunk();
    exitForm();
    exitForm();
}

// FORM MFRC: version 0000 and 0001.  0001 carries the noise offset after the scale, 0000 does not (the offset stays at the constructor's 0, 0).
// The setters run in the order of the file; a seed that is already the multi fractal's seed does not rebuild the noise tables (which is the same table anyway).
void TerrainLoader::loadMfrc(MultiFractal &mf)
{
    enterForm(T("MFRC"));
    const Tag v = versionTag();
    if (v != T("0001") && v != T("0000")) fail("unsupported MFRC version " + tagToString(v));
    enterForm(v);
    note("MFRC/" + tagToString(v));
    enterChunk(T("DATA"));
    mf.setSeed(readUint());
    const bool useBias = readBool32();
    const float bias = readFloat();
    mf.setBias(useBias, bias);
    const bool useGain = readBool32();
    const float gain = readFloat();
    mf.setGain(useGain, gain);
    mf.setNumberOfOctaves(readInt());
    mf.setFrequency(readFloat());
    mf.setAmplitude(readFloat());
    const float sx = readFloat(), sy = readFloat();
    mf.setScale(sx, sy);
    if (v == T("0001"))
    {
        const float ox = readFloat(), oy = readFloat();
        mf.setOffset(ox, oy);
    }
    const int32_t rule = readInt();
    if (rule < 0 || rule >= MultiFractal::CR_COUNT) fail("combination rule out of range");
    mf.setCombinationRule((MultiFractal::CombinationRule)rule);
    exitChunk();
    exitForm();
    exitForm();
}

// ---- groups ----------------------------------------------------------------------------------------------------------
void TerrainLoader::loadShaderGroup()
{
    enterForm(T("SGRP"));
    enterForm(T("0006"));
    note("SGRP/0006");
    while (!atEnd())
    {
        enterChunk(T("SFAM"));
        note("SFAM");
        ShaderFamily fam;
        fam.id = readInt();
        fam.name = readString();
        fam.surfaceProperties = readString();
        fam.rgb[0] = iff_.read_uint8();
        fam.rgb[1] = iff_.read_uint8();
        fam.rgb[2] = iff_.read_uint8();
        fam.shaderSize = readFloat();
        fam.featherClamp = readFloat();
        const int n = readInt();
        for (int k = 0; k < n; ++k)
        {
            ShaderChild c;
            c.shader = readString();
            c.weight = readFloat();
            fam.children.push_back(c);
        }
        exitChunk();
        t_.shaders_.push_back(fam);
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadFloraGroup()
{
    enterForm(T("FGRP"));
    enterForm(T("0008"));
    note("FGRP/0008");
    while (!atEnd())
    {
        enterChunk(T("FFAM"));
        note("FFAM");
        FloraFamily fam;
        fam.id = readInt();
        fam.name = readString();
        fam.rgb[0] = iff_.read_uint8();
        fam.rgb[1] = iff_.read_uint8();
        fam.rgb[2] = iff_.read_uint8();
        fam.density = readFloat();
        fam.floats = readBool32();
        const int n = readInt();
        for (int k = 0; k < n; ++k)
        {
            if (iff_.getChunkLengthLeft() == 0)
            {
                defect("family declares " + std::to_string(n) + " children but the chunk holds only " + std::to_string(k));
                break;
            }
            FloraChild c;
            c.appearance = readString();
            c.weight = readFloat();
            c.sway = readBool32();
            c.displacement = readFloat();
            c.period = readFloat();
            c.alignToTerrain = readBool32();
            c.scale = readBool32();
            c.minScale = readFloat();
            c.maxScale = readFloat();
            fam.children.push_back(c);
        }
        exitChunk();
        t_.flora_.push_back(fam);
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadRadialGroup()
{
    enterForm(T("RGRP"));
    enterForm(T("0003"));
    note("RGRP/0003");
    while (!atEnd())
    {
        enterChunk(T("RFAM"));
        note("RFAM");
        RadialFamily fam;
        fam.id = readInt();
        fam.name = readString();
        fam.rgb[0] = iff_.read_uint8();
        fam.rgb[1] = iff_.read_uint8();
        fam.rgb[2] = iff_.read_uint8();
        fam.density = readFloat();
        const int n = readInt();
        for (int k = 0; k < n; ++k)
        {
            RadialChild c;
            c.shader = readString();
            c.weight = readFloat();
            c.distance = readFloat();
            c.width = readFloat();
            c.height = readFloat();
            c.sway = readBool32();
            c.displacement = readFloat();
            c.period = readFloat();
            c.alignToTerrain = readBool32();
            c.createPlus = readBool32();
            fam.children.push_back(c);
        }
        exitChunk();
        t_.radials_.push_back(fam);
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadEnvironmentGroup()
{
    enterForm(T("EGRP"));
    enterForm(T("0002"));
    note("EGRP/0002");
    while (!atEnd())
    {
        enterForm(T("EFAM"));
        note("EFAM");
        enterChunk(T("DATA"));
        EnvironmentFamily fam;
        fam.id = readInt();
        fam.name = readString();
        fam.rgb[0] = iff_.read_uint8();
        fam.rgb[1] = iff_.read_uint8();
        fam.rgb[2] = iff_.read_uint8();
        fam.featherClamp = readFloat();
        exitChunk();
        // 0013 files: EFAM DATA carries an obsolete tail and one FORM RAMP (256-entry colour ramp) per cloud layer; the 2005
        // client skips both (exitChunk/exitForm), so they surface as tolerated leftovers.
        exitForm();
        t_.environments_.push_back(fam);
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadFractalGroup()
{
    if (!curIsForm(T("MGRP"))) return;
    enterForm(T("MGRP"));
    enterForm(T("0000"));
    note("MGRP/0000(fractal)");
    while (!atEnd())
    {
        enterForm(T("MFAM"));
        note("MFAM");
        enterChunk(T("DATA"));
        FractalFamily fam;
        fam.id = readInt();
        fam.name = readString();
        exitChunk();
        loadMfrc(fam.fractal);
        exitForm();
        t_.fractals_[fam.id] = fam;
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadBitmapGroup()
{
    if (!curIsForm(T("MGRP"))) return;
    enterForm(T("MGRP"));
    enterForm(T("0000"));
    note("MGRP/0000(bitmap)");
    while (!atEnd())
    {
        enterForm(T("MFAM"));
        note("MFAM(bitmap)");
        enterChunk(T("DATA"));
        BitmapFamily fam;
        fam.id = readInt();
        fam.name = readString();
        fam.file = readString();
        exitChunk();
        exitForm();
        t_.bitmaps_.push_back(fam);
    }
    exitForm();
    exitForm();
}

// ---- height data (road / river baked profile) ------------------------------------------------------------------------
// HeightData::load: an optional FORM ROAD or FORM HDTA (the original tries ROAD first, then HDTA; the form is left alone when neither is next).  Its next block is named
// 0000 (a CHUNK 0000 whose 12 byte points are the one and only segment) or 0001 (a FORM 0001 with one CHUNK SGMT per segment); anything else is Fatal
// ("invalid form").  The install's files hold HDTA / 0001 only.
void TerrainLoader::loadHeightData(HeightData &hd)
{
    Tag name = 0;
    if (curIsForm(T("ROAD"))) name = T("ROAD");
    else if (curIsForm(T("HDTA"))) name = T("HDTA");
    else return;
    enterForm(name);
    if (atEnd()) fail("HeightData: invalid form");
    const Tag v = iff_.getCurrentName();                                 // the name of the next block, form or chunk
    if (v == T("0000"))
    {
        enterChunk(v);
        note(tagToString(name) + "/0000");
        std::vector<Vec3> seg;
        const size_t n = iff_.getChunkLengthLeft() / 12;
        for (size_t k = 0; k < n; ++k)
        {
            Vec3 p;
            p.x = readFloat();
            p.y = readFloat();
            p.z = readFloat();
            seg.push_back(p);
        }
        exitChunk();
        hd.segments.push_back(std::move(seg));
    }
    else if (v == T("0001"))
    {
        enterForm(v);
        note(tagToString(name) + "/0001");
        while (!atEnd())
        {
            enterChunk(T("SGMT"));
            note("SGMT");
            std::vector<Vec3> seg;
            const size_t n = iff_.getChunkLengthLeft() / 12;
            for (size_t k = 0; k < n; ++k)
            {
                Vec3 p;
                p.x = readFloat();
                p.y = readFloat();
                p.z = readFloat();
                seg.push_back(p);
            }
            exitChunk();
            hd.segments.push_back(std::move(seg));
        }
        exitForm();
    }
    else
        fail("HeightData: invalid form " + tagToString(v));
    exitForm();
    hd.present = true;
}

// ---- boundaries ------------------------------------------------------------------------------------------------------
bool TerrainLoader::loadBoundary(Layer &layer, Tag tag)
{
    Boundary b;
    b.tag = tag;
    if (tag == T("BCIR"))
    {
        b.kind = Boundary::Circle;
        withVersion(tag, {T("0002")}, [&](Tag v) {
            b.version = 2;
            loadIhdr(b.hdr);
            enterChunk(T("DATA"));
            b.cx = readFloat();
            b.cz = readFloat();
            b.radius = readFloat();
            b.featherFunction = readInt();
            b.featherDistance = clamp01(readFloat());
            exitChunk();
            (void)v;
        });
    }
    else if (tag == T("BREC"))
    {
        b.kind = Boundary::Rectangle;
        withVersion(tag, {T("0002"), T("0003"), T("0004")}, [&](Tag v) {
            loadIhdr(b.hdr);
            enterChunk(T("DATA"));
            b.rect.x0 = readFloat();
            b.rect.z0 = readFloat();
            b.rect.x1 = readFloat();
            b.rect.z1 = readFloat();
            b.featherFunction = readInt();
            b.featherDistance = clamp01(readFloat());
            if (v == T("0002")) b.version = 2;
            else
            {
                b.version = v == T("0003") ? 3 : 4;
                b.localWaterTable = readBool32();
                b.localGlobalWaterTable = readBool32();
                b.waterHeight = readFloat();
                b.waterShaderSize = readFloat();
                b.waterShader = readString();
                if (v == T("0004")) b.waterType = readInt();
            }
            exitChunk();
        });
    }
    else if (tag == T("BPOL"))
    {
        b.kind = Boundary::Polygon;
        withVersion(tag, {T("0005"), T("0007")}, [&](Tag v) {
            loadIhdr(b.hdr);
            enterChunk(T("DATA"));
            const int n = readInt();
            if (n < 0 || (size_t)n * 8 > iff_.getChunkLengthLeft()) fail("bad polygon point count");
            for (int k = 0; k < n; ++k)
            {
                Vec2 p;
                p.x = readFloat();
                p.z = readFloat();
                b.points.push_back(p);
            }
            b.featherFunction = readInt();
            b.featherDistance = readFloat();
            b.localWaterTable = readBool32();
            b.waterHeight = readFloat();
            b.waterShaderSize = readFloat();
            if (v == T("0007"))
            {
                b.version = 7;
                b.waterType = readInt();
            }
            else b.version = 5;
            b.waterShader = readString();
            exitChunk();
        });
    }
    else if (tag == T("BPLN"))
    {
        b.kind = Boundary::Polyline;
        withVersion(tag, {T("0001")}, [&](Tag) {
            b.version = 1;
            loadIhdr(b.hdr);
            enterChunk(T("DATA"));
            const int n = readInt();
            if (n < 0 || (size_t)n * 8 > iff_.getChunkLengthLeft()) fail("bad polyline point count");
            for (int k = 0; k < n; ++k)
            {
                Vec2 p;
                p.x = readFloat();
                p.z = readFloat();
                b.points.push_back(p);
            }
            b.featherFunction = readInt();
            b.featherDistance = readFloat();
            b.width = readFloat();
            exitChunk();
        });
    }
    else return false;
    finishBoundary(b);
    layer.boundaries.push_back(std::move(b));
    return true;
}

// ---- filters ---------------------------------------------------------------------------------------------------------
bool TerrainLoader::loadFilter(Layer &layer, Tag tag)
{
    Filter fl;
    fl.tag = tag;
    if (tag == T("FHGT"))
    {
        fl.kind = Filter::Height;
        withVersion(tag, {T("0002")}, [&](Tag) {
            fl.version = 2;
            loadIhdr(fl.hdr);
            enterChunk(T("DATA"));
            fl.low = readFloat();
            fl.high = readFloat();
            fl.featherFunction = readInt();
            fl.featherDistance = clamp01(readFloat());
            exitChunk();
        });
    }
    else if (tag == T("FFRA"))
    {
        fl.kind = Filter::Fractal;
        withVersion(tag, {T("0005")}, [&](Tag) {
            fl.version = 5;
            loadIhdr(fl.hdr);
            enterForm(T("DATA"));
            enterChunk(T("PARM"));
            fl.familyId = readInt();
            fl.featherFunction = readInt();
            fl.featherDistance = clamp01(readFloat());
            fl.low = readFloat();
            fl.high = readFloat();
            fl.scaleY = readFloat();
            exitChunk();
            exitForm();
        });
    }
    else if (tag == T("FSLP"))
    {
        fl.kind = Filter::Slope;
        withVersion(tag, {T("0002")}, [&](Tag) {
            fl.version = 2;
            loadIhdr(fl.hdr);
            enterChunk(T("DATA"));
            fl.low = readFloat();                       // angles in degrees
            fl.high = readFloat();
            fl.featherFunction = readInt();
            fl.featherDistance = clamp01(readFloat());
            exitChunk();
        });
    }
    else if (tag == T("FDIR"))
    {
        fl.kind = Filter::Direction;
        withVersion(tag, {T("0000")}, [&](Tag) {
            fl.version = 0;
            loadIhdr(fl.hdr);
            enterChunk(T("DATA"));
            fl.low = readFloat();
            fl.high = readFloat();
            fl.featherFunction = readInt();
            fl.featherDistance = clamp01(readFloat());
            exitChunk();
        });
    }
    else if (tag == T("FSHD"))
    {
        fl.kind = Filter::Shader;
        withVersion(tag, {T("0000")}, [&](Tag) {
            fl.version = 0;
            loadIhdr(fl.hdr);
            enterChunk(T("DATA"));
            fl.familyId = readInt();
            exitChunk();
        });
    }
    else if (tag == T("FBIT"))
    {
        fl.kind = Filter::Bitmap;
        withVersion(tag, {T("0000")}, [&](Tag) {
            fl.version = 0;
            loadIhdr(fl.hdr);
            enterForm(T("DATA"));
            enterChunk(T("PARM"));
            // the 2005 loader reads these 5 fields; hoth.trn carries a 6th float it ignores
            fl.familyId = readInt();
            fl.featherFunction = readInt();
            fl.featherDistance = clamp01(readFloat());
            fl.low = readFloat();
            fl.high = readFloat();
            exitChunk();
            exitForm();
        });
    }
    else return false;
    layer.filters.push_back(std::move(fl));
    return true;
}

// ---- affectors -------------------------------------------------------------------------------------------------------
bool TerrainLoader::loadAffector(Layer &layer, Tag tag)
{
    Affector a;
    a.tag = tag;
    auto flora = [&](Affector::Kind kind, Tag ver, uint32_t vnum) {
        a.kind = kind;
        withVersion(tag, {ver}, [&](Tag) {
            a.version = vnum;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.familyId = readInt();
            a.operation = readInt();
            a.removeAll = readBool32();
            a.densityOverride = readBool32();
            a.densityValue = readFloat();
            exitChunk();
        });
    };
    if (tag == T("AHCN"))
    {
        a.kind = Affector::HeightConstant;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.operation = readInt();
            a.height = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("AHFR"))
    {
        a.kind = Affector::HeightFractal;
        withVersion(tag, {T("0003")}, [&](Tag) {
            a.version = 3;
            loadIhdr(a.hdr);
            enterForm(T("DATA"));
            enterChunk(T("PARM"));
            a.familyId = readInt();
            a.operation = readInt();
            a.height = readFloat();                     // height = scaleY
            exitChunk();
            exitForm();
        });
    }
    else if (tag == T("AHTR"))
    {
        a.kind = Affector::HeightTerrace;
        withVersion(tag, {T("0004")}, [&](Tag) {
            a.version = 4;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.fraction = readFloat();
            a.height = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("ACCN"))
    {
        a.kind = Affector::ColorConstant;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.operation = readInt();
            a.rgb[0] = iff_.read_uint8();
            a.rgb[1] = iff_.read_uint8();
            a.rgb[2] = iff_.read_uint8();
            exitChunk();
        });
    }
    else if (tag == T("ACRH"))
    {
        a.kind = Affector::ColorRampHeight;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.operation = readInt();
            a.height = readFloat();
            a.highHeight = readFloat();
            a.image = readString();
            exitChunk();
        });
    }
    else if (tag == T("ACRF"))
    {
        a.kind = Affector::ColorRampFractal;
        withVersion(tag, {T("0001")}, [&](Tag) {
            a.version = 1;
            loadIhdr(a.hdr);
            enterForm(T("DATA"));
            enterChunk(T("PARM"));
            a.familyId = readInt();
            a.operation = readInt();
            a.image = readString();
            exitChunk();
            exitForm();
        });
    }
    else if (tag == T("ASCN"))
    {
        a.kind = Affector::ShaderConstant;
        withVersion(tag, {T("0001")}, [&](Tag) {
            a.version = 1;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.familyId = readInt();
            a.useFeatherClamp = readBool32();
            a.featherClamp = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("ASRP"))
    {
        a.kind = Affector::ShaderReplace;
        withVersion(tag, {T("0001")}, [&](Tag) {
            a.version = 1;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.familyId = readInt();
            a.familyId2 = readInt();
            a.useFeatherClamp = readBool32();
            a.featherClamp = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("AENV"))
    {
        a.kind = Affector::Environment;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.familyId = readInt();
            a.useFeatherClamp = readBool32();
            a.featherClamp = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("AEXC"))
    {
        a.kind = Affector::Exclude;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            if (curIsChunk(T("DATA")))
            {
                enterChunk(T("DATA"));
                exitChunk();
            }
            else defect("AffectorExclude has no DATA chunk");   // kaas.trn
        });
    }
    else if (tag == T("APAS"))
    {
        a.kind = Affector::Passable;
        withVersion(tag, {T("0000")}, [&](Tag) {
            a.version = 0;
            loadIhdr(a.hdr);
            enterChunk(T("DATA"));
            a.passable = iff_.read_uint8() != 0;
            a.passableThreshold = readFloat();
            exitChunk();
        });
    }
    else if (tag == T("AFDF")) flora(Affector::FloraDynamicFar, T("0002"), 2);
    else if (tag == T("AFDN")) flora(Affector::FloraDynamicNear, T("0002"), 2);
    else if (tag == T("AFSC")) flora(Affector::FloraStaticCollidable, T("0004"), 4);
    else if (tag == T("AFSN")) flora(Affector::FloraStaticNonCollidable, T("0004"), 4);
    else if (tag == T("AROA"))
    {
        a.kind = Affector::Road;
        // AffectorRoad::load: versions 0000 .. 0005.  The install holds 0005 only.
        //   0000  the item header and an empty DATA chunk
        //   0001  DATA chunk: two points, the width                                     (no height data)
        //   0002  FORM DATA { height data (ROAD / HDTA, optional), CHUNK DATA as 0001 }
        //   0003  0002 + family id, feather function, feather distance (clamped to 0 .. 1: below 0 -> 0, above 1 -> 1, a NaN stays: `fcomp; test ah, 5; jp`); the shader feather is the road's own
        //   0004  0003 with a counted point list instead of the two points
        //   0005  0004 + the shader feather function and distance (clamped)
        // What a version does not read keeps the AffectorBoundaryPoly / AffectorRoad constructor's value: width 4.0, feather function 0, feather distance 0.5, family 0
        // shader feather function 0, shader feather distance 0.5.
        withVersion(tag, {T("0000"), T("0001"), T("0002"), T("0003"), T("0004"), T("0005")}, [&](Tag v) {
            const uint32_t n = v - T("0000");                                            // the version digit
            a.version = n;
            a.width = 4.0f;
            a.featherFunction = 0;
            a.featherDistance = 0.5f;
            a.familyId = 0;
            a.shaderFeatherFunction = 0;
            a.shaderFeatherDistance = 0.5f;
            loadIhdr(a.hdr);
            if (n == 0)
            {
                enterChunk(T("DATA"));
                exitChunk();
                return;
            }
            if (n >= 2)
            {
                enterForm(T("DATA"));
                loadHeightData(a.heightData);
            }
            enterChunk(T("DATA"));
            if (n <= 3)
            {
                for (int k = 0; k < 2; ++k)
                {
                    Vec2 p;
                    p.x = readFloat();
                    p.z = readFloat();
                    a.points.push_back(p);
                }
            }
            else
            {
                // `if (0 < count) do { ... } while (--count)`: a count of zero or below reads no point and the load goes on with the width
                const int count = readInt();
                if (count > 0 && (size_t)count * 8 > iff_.getChunkLengthLeft()) fail("bad road point count");
                for (int k = 0; k < count; ++k)
                {
                    Vec2 p;
                    p.x = readFloat();
                    p.z = readFloat();
                    a.points.push_back(p);
                }
            }
            a.width = readFloat();
            if (n >= 3)
            {
                a.familyId = readInt();
                a.featherFunction = readInt();
                a.featherDistance = clamp01(readFloat());
                if (n <= 4)
                {
                    a.shaderFeatherFunction = a.featherFunction;
                    a.shaderFeatherDistance = a.featherDistance;
                }
                else
                {
                    a.shaderFeatherFunction = readInt();
                    a.shaderFeatherDistance = clamp01(readFloat());
                }
            }
            exitChunk();
            if (n >= 2) exitForm();
        });
    }
    else if (tag == T("ARIV"))
    {
        a.kind = Affector::River;
        withVersion(tag, {T("0005")}, [&](Tag) {
            a.version = 5;
            loadIhdr(a.hdr);
            enterForm(T("DATA"));
            loadHeightData(a.heightData);
            enterChunk(T("DATA"));
            const int n = readInt();
            if (n < 0 || (size_t)n * 8 > iff_.getChunkLengthLeft()) fail("bad river point count");
            for (int k = 0; k < n; ++k)
            {
                Vec2 p;
                p.x = readFloat();
                p.z = readFloat();
                a.points.push_back(p);
            }
            a.width = readFloat();
            a.familyId = readInt();                   // bank shader family
            a.familyId2 = readInt();                  // bottom shader family
            a.featherFunction = readInt();
            a.featherDistance = clamp01(readFloat());
            a.trenchDepth = readFloat();
            a.velocity = readFloat();
            a.hasLocalWaterTable = readBool32();
            a.waterDepth = readFloat();
            a.waterWidth = readFloat();
            a.waterShaderSize = readFloat();
            a.waterShader = readString();
            exitChunk();
            exitForm();
        });
    }
    else return false;
    finishAffector(a);
    layer.affectors.push_back(std::move(a));
    return true;
}

// ---- layers ----------------------------------------------------------------------------------------------------------
void TerrainLoader::loadLayerItem(Layer &layer)
{
    if (!iff_.isCurrentForm())
    {
        skipCurrent("unexpected chunk in layer:");
        return;
    }
    const Tag tag = iff_.getCurrentName();
    if (tag == T("LAYR"))
    {
        layer.children.push_back(loadLayer());
        return;
    }
    if (tag == T("BALL") || tag == T("BSPL") || tag == T("AHSM") || tag == T("AHBM") || tag == T("ACBM") || tag == T("ASBM") || tag == T("AFBM"))
    {
        skipCurrent("unsupported legacy layer item");
        return;
    }
    if (loadBoundary(layer, tag)) return;
    if (loadFilter(layer, tag)) return;
    if (loadAffector(layer, tag)) return;
    skipCurrent("unknown layer item");
}

std::unique_ptr<Layer> TerrainLoader::loadLayer()
{
    std::unique_ptr<Layer> layer(new Layer());
    enterForm(T("LAYR"));
    const Tag v = versionTag();
    // Layer::load reads LAYR 0000 .. 0004.  The terrain files hold 0003; the .lay files of the install 0003 and 0004
    // (0004 has one more int between "invert filters" and "expanded", read and dropped).  0000 .. 0002 are in no file of the install and are not supported.
    if (v != T("0003") && v != T("0004")) fail("unsupported LAYR version " + tagToString(v));
    enterForm(v);
    note("LAYR/" + tagToString(v));
    layer->version = v == T("0004") ? 4 : 3;
    loadIhdr(layer->hdr);
    enterChunk(T("ADTA"));
    layer->invertBoundaries = readBool32();
    layer->invertFilters = readBool32();
    if (v == T("0004")) readInt();
    layer->expanded = readBool32();
    layer->notes = readString();
    exitChunk();
    while (!atEnd()) loadLayerItem(*layer);
    exitForm();
    exitForm();
    return layer;
}

void TerrainLoader::loadLayers()
{
    if (!curIsForm(T("LYRS"))) return;
    enterForm(T("LYRS"));
    note("LYRS");
    while (!atEnd()) t_.layers_.push_back(loadLayer());
    exitForm();
}

void TerrainLoader::loadGroups()
{
    loadShaderGroup();
    loadFloraGroup();
    loadRadialGroup();
    loadEnvironmentGroup();
    loadFractalGroup();
    loadBitmapGroup();
}

// ---- file level ------------------------------------------------------------------------------------------------------
void TerrainLoader::loadBaked()
{
    // BakedTerrain: 0001 = DATA(mapWidth, chunkWidth, width, height) + WMAP + SMAP bit maps; 0000 (0013 files) = DATA(3 ints) + empty WMAP/SMAP.
    const Tag v = versionTag();
    if (v != T("0000") && v != T("0001")) fail("unsupported baked terrain version " + tagToString(v));
    enterForm(v);
    note("BAKED/" + tagToString(v));
    BakedTerrain &bk = t_.baked_;
    bk.version = v == T("0001") ? 1 : 0;
    enterChunk(T("DATA"));
    if (v == T("0001"))
    {
        bk.mapWidth = readFloat();
        bk.chunkWidth = readFloat();
        bk.width = readInt();
        bk.height = readInt();
    }
    else
    {
        readInt();
        readInt();
        readInt();
    }
    exitChunk();
    auto rest = [&](Tag name, std::vector<uint8_t> &dst) {
        enterChunk(name);
        dst.resize(iff_.getChunkLengthLeft());
        if (!dst.empty()) iff_.read_bytes(dst.data(), dst.size());
        exitChunk();
    };
    rest(T("WMAP"), bk.waterMap);
    rest(T("SMAP"), bk.slopeMap);
    exitForm();
}

void TerrainLoader::loadPtatHeader(uint32_t version)
{
    TerrainHeader &h = t_.header_;
    h.version = version;
    enterChunk(T("DATA"));
    h.name = readString();
    h.mapWidth = readFloat();
    h.chunkWidth = readFloat();
    h.tilesPerChunk = readInt();
    h.useGlobalWaterTable = readBool32();
    h.globalWaterTableHeight = readFloat();
    h.globalWaterTableShaderSize = readFloat();
    h.globalWaterTableShader = readString();
    h.environmentCycleTime = readFloat();
    if (version == 13)
    {   // 0013 carries a block the 2005 loader reads and discards
        readString();
        readString();
        readFloat();
        readString();
        readFloat();
        readString();
        readFloat();
        readString();
        readFloat();
        readInt();
        readString();
    }
    auto tier = [&](TerrainHeader::FloraTier &ft) {
        ft.minDist = readFloat();
        ft.maxDist = readFloat();
        ft.tileSize = readFloat();
        ft.tileBorder = readFloat();
        ft.seed = readUint();
    };
    tier(h.collidable);
    tier(h.nonCollidable);
    tier(h.radialNear);
    tier(h.radialFar);
    exitChunk();
}

void TerrainLoader::loadPtat()
{
    enterForm(T("PTAT"));
    const Tag v = versionTag();
    if (v != T("0013") && v != T("0014")) fail("unsupported PTAT version " + tagToString(v));
    enterForm(v);
    note("PTAT/" + tagToString(v));
    loadPtatHeader(v == T("0013") ? 13 : 14);
    enterForm(T("TGEN"));
    enterForm(T("0000"));
    note("TGEN/0000");
    loadGroups();
    loadLayers();
    exitForm();
    exitForm();
    loadBaked();
    exitForm();
    exitForm();
}

void TerrainLoader::loadStat()
{
    enterForm(T("STAT"));
    enterForm(T("0000"));
    note("STAT/0000");
    t_.space_ = true;
    static const char *sections[] = {"INFO", "CLEA", "AMBI", "PARA", "ENVI", "FOG ", "STAR", "DUST", "SKYB", "DIST", "PLAN", "CELE"};
    while (!atEnd())
    {
        if (!iff_.isCurrentForm())
        {
            skipCurrent("unexpected chunk in STAT:");
            continue;
        }
        const Tag tg = iff_.getCurrentName();
        bool known = false;
        for (const char *sct : sections) known = known || tg == TAG_STR(sct);
        if (!known)
        {
            skipCurrent("unknown space section");
            continue;
        }
        enterForm(tg);
        note(tagToString(tg));
        enterChunk(T("0000"));
        while (iff_.getChunkLengthLeft()) iff_.read_uint8();   // sections are opaque (environment colors, textures, celestial placement)
        exitChunk();
        exitForm();
    }
    exitForm();
    exitForm();
}

void TerrainLoader::loadFile()
{
    if (!iff_.isIff()) fail("not an IFF");
    try
    {
        if (curIsForm(T("PTAT"))) loadPtat();
        else if (curIsForm(T("STAT"))) loadStat();
        else fail("root form is neither PTAT nor STAT");
    }
    catch (const ParseError &) { throw; }
    catch (const std::exception &e) { throw ParseError(where() + ": " + e.what()); }
    if (!atEnd()) unknown("trailing data after root form");
    for (auto &l : t_.layers_) finishLayer(*l, 0);
}

// ---- derived data ----------------------------------------------------------------------------------------------------
void TerrainLoader::finishBoundary(Boundary &b)
{
    switch (b.kind)
    {
    case Boundary::Rectangle:
    {
        if (b.rect.x0 > b.rect.x1) std::swap(b.rect.x0, b.rect.x1);
        if (b.rect.z0 > b.rect.z1) std::swap(b.rect.z0, b.rect.z1);
        const float w = std::fabs(b.rect.x1 - b.rect.x0), h = std::fabs(b.rect.z1 - b.rect.z0);
        const float feather = 0.5f * (w < h ? w : h) * b.featherDistance;
        b.innerRect = b.rect;
        b.innerRect.x0 += feather;
        b.innerRect.z0 += feather;
        b.innerRect.x1 -= feather;
        b.innerRect.z1 -= feather;
        break;
    }
    case Boundary::Polygon:
    case Boundary::Polyline:
    {
        b.rect.x0 = b.rect.z0 = 3.4028235e38f;
        b.rect.x1 = b.rect.z1 = -3.4028235e38f;
        for (const Vec2 &p : b.points)
        {
            if (p.x < b.rect.x0) b.rect.x0 = p.x;
            if (p.x > b.rect.x1) b.rect.x1 = p.x;
            if (p.z < b.rect.z0) b.rect.z0 = p.z;
            if (p.z > b.rect.z1) b.rect.z1 = p.z;
        }
        if (b.kind == Boundary::Polyline)
        {
            b.rect.x0 -= b.width;
            b.rect.x1 += b.width;
            b.rect.z0 -= b.width;
            b.rect.z1 += b.width;
        }
        break;
    }
    default: break;
    }
}

void TerrainLoader::finishAffector(Affector &a)
{
    if (a.kind == Affector::Road || a.kind == Affector::River)
    {
        a.extent.x0 = a.extent.z0 = 3.4028235e38f;
        a.extent.x1 = a.extent.z1 = -3.4028235e38f;
        for (const Vec2 &p : a.points)
        {
            if (p.x < a.extent.x0) a.extent.x0 = p.x;
            if (p.x > a.extent.x1) a.extent.x1 = p.x;
            if (p.z < a.extent.z0) a.extent.z0 = p.z;
            if (p.z > a.extent.z1) a.extent.z1 = p.z;
        }
        a.extent.x0 -= a.width;
        a.extent.z0 -= a.width;
        a.extent.x1 += a.width;
        a.extent.z1 += a.width;
        a.lengths.assign(1, 0.0f);
        a.lengthTotals.assign(1, 0.0f);
        for (size_t k = 1; k < a.points.size(); ++k)
        {
            const float dx = a.points[k].x - a.points[k - 1].x, dz = a.points[k].z - a.points[k - 1].z;
            const float len = std::sqrt(dx * dx + dz * dz);
            a.lengths.push_back(len);
            a.lengthTotals.push_back(len + a.lengthTotals[k - 1]);
        }
        if (a.kind == Affector::River)
        {
            a.riverFractal = std::make_shared<MultiFractal>();
            a.riverFractal->setScale(0.01f, 0.01f);
            a.riverFractal->setGain(true, 0.9f);
            a.riverFractal->setNumberOfOctaves(3);
        }
    }
}

void TerrainLoader::finishLayer(Layer &l, int depth)
{
    l.depth = depth;
    l.hasActiveBoundaries = l.hasActiveFilters = l.hasActiveAffectors = l.hasActiveLayers = false;
    for (auto &b : l.boundaries) l.hasActiveBoundaries = l.hasActiveBoundaries || b.hdr.active;
    for (auto &fl : l.filters) l.hasActiveFilters = l.hasActiveFilters || fl.hdr.active;
    bool heightAff = false;
    for (auto &a : l.affectors)
    {
        if (a.hdr.active)
        {
            l.hasActiveAffectors = true;
            heightAff = heightAff || a.affectsHeight();
        }
    }
    bool childHeight = false;
    for (auto &c : l.children)
    {
        finishLayer(*c, depth + 1);
        if (c->hdr.active)
        {
            l.hasActiveLayers = true;
            childHeight = childHeight || c->affectsHeight;
        }
    }
    l.affectsHeight = heightAff || childHeight;
}

// The family group of a .lay file is read and thrown away: the layer's affectors name families of the terrain they are added to.  Each group loader of the original (SGRP
// versions 0000 .. 0006, FGRP, RGRP, EGRP versions 0000 .. 0002, MGRP) enters its FORM when the next block carries its tag, reads the version
// it knows and leaves the FORM (Iff::exitForm jumps to its end), so that whatever version the file holds, the next block is the next group (the install's .lay files hold SGRP 0004
// and EGRP 0001, the .trn files SGRP 0006 and EGRP 0002).
void TerrainLoader::discardGroup(Tag name)
{
    if (!curIsForm(name))
        return;
    iff_.enterForm();
    iff_.exitForm();
    note(tagToString(name) + "(discarded)");
}

// ShaderGroup, FloraGroup, RadialGroup, EnvironmentGroup and FractalGroup are loaded in this order, each into a throw-away object,
// then the Layer is made and loaded (vtable slot 4)
std::unique_ptr<Layer> TerrainLoader::importLayer()
{
    if (!iff_.isIff()) fail("not an IFF");
    discardGroup(T("SGRP"));
    discardGroup(T("FGRP"));
    discardGroup(T("RGRP"));
    discardGroup(T("EGRP"));
    discardGroup(T("MGRP"));
    std::unique_ptr<Layer> layer = loadLayer();
    finishLayer(*layer, 0);
    return layer;
}

// on an IFF whose root is a FORM MFRC (tools and tests; the terrain files reach the same reader through the fractal group)
bool loadMultiFractal(const std::vector<uint8_t> &formImage, MultiFractal &out, ParseReport &report)
{
    Terrain scratch;
    Iff iff(formImage);
    TerrainLoader loader(iff, report, scratch);
    try
    {
        loader.loadMfrc(out);
    }
    catch (const std::exception &e)
    {
        report.errors.push_back(e.what());
        return false;
    }
    return true;
}

std::unique_ptr<Layer> Terrain::importLayer(const std::vector<uint8_t> &data, ParseReport &report)
{
    Terrain scratch;                                  // the groups the file holds
    Iff iff(data);
    TerrainLoader loader(iff, report, scratch);
    try
    {
        return loader.importLayer();
    }
    catch (const std::exception &e)
    {
        report.errors.push_back(e.what());
        return std::unique_ptr<Layer>();
    }
}

bool Terrain::load(const std::vector<uint8_t> &data, ParseReport &report)
{
    *this = Terrain();   // (move-assign of an empty object; members are movable)
    Iff iff(data);
    TerrainLoader loader(iff, report, *this);
    try
    {
        loader.loadFile();
    }
    catch (const std::exception &e)
    {
        report.errors.push_back(e.what());
        return false;
    }
    return report.errors.empty();
}

}} // namespace swg::terrain
