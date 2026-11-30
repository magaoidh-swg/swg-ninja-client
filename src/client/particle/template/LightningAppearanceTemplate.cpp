// LightningAppearanceTemplate.cpp -- see LightningAppearanceTemplate.h.
#include "LightningAppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleIff.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    const Tag TAG_LEFX = TAG_STR("LEFX");
    bool s_installed = false;
    LightningAppearanceTemplate::CreateAppearanceFunction s_createAppearance = nullptr;
    bool s_loggedUnimplemented = false;

    // The four point amplitude curve that the 0000 loader builds from the one amplitude value of the file.
    void buildAmplitude(WaveForm &curve, float amplitude)
    {
        curve.clear();
        const float stops[][2] = { { 0.0f, 0.0f }, { 0.5f, amplitude }, { 0.95f, amplitude }, { 1.0f, 0.0f } };
        for (const auto &stop : stops)
            curve.insert(WaveFormControlPoint(stop[0], stop[1]));
    }

    // The amplitude accessors walk a fresh iterator to the n-th control point.  WaveFormControlPointIter::reset also draws a random initial percent,
    // so every accessor call consumes one Random::random(), exactly like the original.
    const WaveFormControlPoint &controlPointAt(const WaveForm &curve, int ordinal)
    {
        WaveFormControlPointIter walker;
        walker.reset(curve.getIteratorBegin());
        for (int step = 0; step < ordinal; ++step)
            ++walker.m_iter;
        return *walker.m_iter;
    }

    // typed reads of the LEFX chunk
    class ChunkIn
    {
    public:
        explicit ChunkIn(Iff &source) : m_source(source) {}
        float real() { return m_source.read_float(); }
        uint32_t word() { return m_source.read_uint32(); }
        std::string text() { return m_source.read_string(); }
        void dropByte() { m_source.read_uint8(); }

        // red, green, blue in file order; the alpha channel is always opaque
        VectorArgb opaqueColor()
        {
            const float red = real();
            const float green = real();
            const float blue = real();
            return VectorArgb(1.0f, red, green, blue);
        }
    private:
        Iff &m_source;
    };

    // The three paths of the chunk, in file order.
    void readPaths(ChunkIn &in, std::string &startPath, std::string &endPath, std::string &soundPath)
    {
        startPath = in.text();
        endPath = in.text();
        soundPath = in.text();
    }

    // thickness, alpha, colour and chaos: the start of both bolt blocks of every version
    void readBoltLook(ChunkIn &in, float &thickness, float &alpha, VectorArgb &color, float &chaos)
    {
        thickness = in.real();
        alpha = in.real();
        color = in.opaqueColor();
        chaos = in.real();
    }
}

// ---- life cycle -------------------------------------------------------------------------------------------------------------------------
// the member values are the initialisers of the header
LightningAppearanceTemplate::LightningAppearanceTemplate() : AppearanceTemplate("") {}

LightningAppearanceTemplate::LightningAppearanceTemplate(const char *name, Iff *iff) : AppearanceTemplate(name) {
    if (iff != nullptr)
        load(*iff);
}

LightningAppearanceTemplate::~LightningAppearanceTemplate() {}

AppearanceTemplate *
LightningAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new LightningAppearanceTemplate(name, iff);
}

void
LightningAppearanceTemplate::install()
{
    s_installed = true;
    AppearanceTemplateList::assignBinding(TAG_LEFX, create);
    ExitChain::add(&LightningAppearanceTemplate::remove, "LightningAppearanceTemplate::remove()");
}

void
LightningAppearanceTemplate::remove()
{
    AppearanceTemplateList::removeBinding(TAG_LEFX);
    s_installed = false;
}

bool
LightningAppearanceTemplate::isInstalled()
{
    return s_installed;
}

Tag
LightningAppearanceTemplate::getTag()
{
    return TAG_LEFX;
}

void
LightningAppearanceTemplate::setCreateAppearanceFunction(CreateAppearanceFunction factory)
{
    s_createAppearance = factory;
}

// the original does `new LightningAppearance(this)`
Appearance *
LightningAppearanceTemplate::createAppearance() const
{
    if (s_createAppearance != nullptr)
        return s_createAppearance(this);
    if (!s_loggedUnimplemented)
    {
        s_loggedUnimplemented = true;
        std::fprintf(stderr, "UNIMPLEMENTED LightningAppearanceTemplate::createAppearance: LightningAppearance belongs to the particle runtime package\n");
    }
    return nullptr;
}

// ---- load -------------------------------------------------------------------------------------------------------------------------------
// a missing FORM LEFX or an unknown version leaves the defaults.  (The original finishes with Iff::allowNonlinearFunctions and
// goToTopOfForm, which the read-only Iff does not need.)
void
LightningAppearanceTemplate::load(Iff &iff)
{
    if (!iff.enterForm(TAG_LEFX))
        return;
    const Tag found = iff.getCurrentName();
    if (found == ParticleIff::tag0000())
        load_0000(iff);
    else if (found == ParticleIff::tag0001())
        load_0001(iff);
    else if (found == ParticleIff::tag0002())
        load_0002(iff);
    ParticleIff::exitForm(iff);
}

// the single amplitude of each bolt becomes a four point curve, the stretch distance is shared and the bolts get an appearance per bolt
void
LightningAppearanceTemplate::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "LightningAppearanceTemplate::load_0000");
    m_particleTexture.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "LightningAppearanceTemplate::load_0000");
    ChunkIn in(iff);

    m_largeBoltPercent = in.real();
    readPaths(in, m_startAppearancePath, m_endAppearancePath, m_soundPath);

    readBoltLook(in, m_largeBoltThickness, m_largeBoltAlpha, m_largeBoltColor, m_largeBoltChaos);
    buildAmplitude(m_largeBoltAmplitude, in.real());
    readBoltLook(in, m_smallBoltThickness, m_smallBoltAlpha, m_smallBoltColor, m_smallBoltChaos);
    buildAmplitude(m_smallBoltAmplitude, in.real());
    m_largeBoltShaderStretchDistance = m_smallBoltShaderStretchDistance = in.real();

    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
    m_startAppearanceCount = m_endAppearanceCount = AC_onePerBolt;
}

// the amplitude curves are WVFM forms now; the arcs are new; one stretch distance for both bolts
void
LightningAppearanceTemplate::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "LightningAppearanceTemplate::load_0001");
    m_particleTexture.load(iff);
    m_largeBoltAmplitude.load(iff);
    m_smallBoltAmplitude.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "LightningAppearanceTemplate::load_0001");
    ChunkIn in(iff);

    m_largeBoltPercent = in.real();
    readPaths(in, m_startAppearancePath, m_endAppearancePath, m_soundPath);
    m_largeBoltShaderStretchDistance = m_smallBoltShaderStretchDistance = in.real();
    m_startAppearanceCount = static_cast<AppearanceCount>(in.word());
    m_endAppearanceCount = static_cast<AppearanceCount>(in.word());
    in.dropByte();

    readBoltLook(in, m_largeBoltThickness, m_largeBoltAlpha, m_largeBoltColor, m_largeBoltChaos);
    m_largeBoltArc = in.real();
    readBoltLook(in, m_smallBoltThickness, m_smallBoltAlpha, m_smallBoltColor, m_smallBoltChaos);
    m_smallBoltArc = in.real();

    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

// each bolt has its own stretch distance and scroll speed
void
LightningAppearanceTemplate::load_0002(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0002(), "LightningAppearanceTemplate::load_0002");
    m_particleTexture.load(iff);
    m_largeBoltAmplitude.load(iff);
    m_smallBoltAmplitude.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "LightningAppearanceTemplate::load_0002");
    ChunkIn in(iff);

    m_largeBoltPercent = in.real();
    readPaths(in, m_startAppearancePath, m_endAppearancePath, m_soundPath);
    m_startAppearanceCount = static_cast<AppearanceCount>(in.word());
    m_endAppearanceCount = static_cast<AppearanceCount>(in.word());

    readBoltLook(in, m_largeBoltThickness, m_largeBoltAlpha, m_largeBoltColor, m_largeBoltChaos);
    m_largeBoltArc = in.real();
    m_largeBoltShaderStretchDistance = in.real();
    m_largeBoltShaderScrollSpeed = in.real();

    readBoltLook(in, m_smallBoltThickness, m_smallBoltAlpha, m_smallBoltColor, m_smallBoltChaos);
    m_smallBoltArc = in.real();
    m_smallBoltShaderStretchDistance = in.real();
    m_smallBoltShaderScrollSpeed = in.real();

    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

// ---- write ------------------------------------------------------------------------------------------------------------------------------
// always version 0002
void
LightningAppearanceTemplate::write(ParticleIff::Writer &sink) const
{
    sink.insertForm(TAG_LEFX);
    sink.insertForm(ParticleIff::tag0002());
    m_particleTexture.write(sink);

    std::vector<uint8_t> image;
    for (const WaveForm *curve : { &m_largeBoltAmplitude, &m_smallBoltAmplitude })
    {
        curve->write(image);
        sink.insertBlock(image);
    }

    sink.insertChunk(ParticleIff::tag0000());
    sink.insertChunkData(m_largeBoltPercent);
    for (const std::string *path : { &m_startAppearancePath, &m_endAppearancePath, &m_soundPath })
        sink.insertChunkString(path->c_str());
    sink.insertChunkData(static_cast<uint32_t>(m_startAppearanceCount));
    sink.insertChunkData(static_cast<uint32_t>(m_endAppearanceCount));

    // the large bolt block, then the small one: thickness, alpha, colour, chaos, arc, stretch distance, scroll speed
    const float largeBolt[] = { m_largeBoltThickness, m_largeBoltAlpha, m_largeBoltColor.r, m_largeBoltColor.g, m_largeBoltColor.b,
                                m_largeBoltChaos, m_largeBoltArc, m_largeBoltShaderStretchDistance, m_largeBoltShaderScrollSpeed };
    const float smallBolt[] = { m_smallBoltThickness, m_smallBoltAlpha, m_smallBoltColor.r, m_smallBoltColor.g, m_smallBoltColor.b,
                                m_smallBoltChaos, m_smallBoltArc, m_smallBoltShaderStretchDistance, m_smallBoltShaderScrollSpeed };
    for (float field : largeBolt)
        sink.insertChunkData(field);
    for (float field : smallBolt)
        sink.insertChunkData(field);
    sink.exitChunk();

    sink.exitForm();
    sink.exitForm();
}

// ---- accessors --------------------------------------------------------------------------------------------------------------------------
// the large bolt share is kept inside [0, 1]
void
LightningAppearanceTemplate::setLargeBoltPercent(float share)
{
    if (share < 0.0f)
        share = 0.0f;
    else if (share > 1.0f)
        share = 1.0f;
    m_largeBoltPercent = share;
}

// The colour setters leave the alpha channel as it is.
void
LightningAppearanceTemplate::setLargeBoltColor(float red, float green, float blue)
{
    m_largeBoltColor.r = red;
    m_largeBoltColor.g = green;
    m_largeBoltColor.b = blue;
}

void
LightningAppearanceTemplate::setSmallBoltColor(float red, float green, float blue)
{
    m_smallBoltColor.r = red;
    m_smallBoltColor.g = green;
    m_smallBoltColor.b = blue;
}

// Amplitude curve readers (base, start amplitude, start until, end from, end amplitude; the large bolt, then the small bolt).
// The control point is 0 start, 1 base, 2 end-from, 3 end.
float LightningAppearanceTemplate::getLargeBoltBaseAmplitude() const    { return controlPointAt(m_largeBoltAmplitude, 1).getValue(); }
float LightningAppearanceTemplate::getLargeBoltStartAmplitude() const   { return controlPointAt(m_largeBoltAmplitude, 0).getValue(); }
float LightningAppearanceTemplate::getLargeBoltStartUntil() const       { return controlPointAt(m_largeBoltAmplitude, 1).getPercent(); }
float LightningAppearanceTemplate::getLargeBoltEndFrom() const          { return controlPointAt(m_largeBoltAmplitude, 2).getPercent(); }
float LightningAppearanceTemplate::getLargeBoltEndAmplitude() const     { return controlPointAt(m_largeBoltAmplitude, 3).getValue(); }
float LightningAppearanceTemplate::getSmallBoltBaseAmplitude() const    { return controlPointAt(m_smallBoltAmplitude, 1).getValue(); }
float LightningAppearanceTemplate::getSmallBoltStartAmplitude() const   { return controlPointAt(m_smallBoltAmplitude, 0).getValue(); }
float LightningAppearanceTemplate::getSmallBoltStartUntil() const       { return controlPointAt(m_smallBoltAmplitude, 1).getPercent(); }
float LightningAppearanceTemplate::getSmallBoltEndFrom() const          { return controlPointAt(m_smallBoltAmplitude, 2).getPercent(); }
float LightningAppearanceTemplate::getSmallBoltEndAmplitude() const     { return controlPointAt(m_smallBoltAmplitude, 3).getValue(); }

void
LightningAppearanceTemplate::setShader(const char *path, int frameCount, float framesPerSecond, int startFrame, int endFrame)
{
    m_particleTexture.setShaderPath(path);
    m_particleTexture.setFrameCount(frameCount);
    m_particleTexture.setFramesPerSecond(framesPerSecond);
    m_particleTexture.setStartFrame(startFrame);
    m_particleTexture.setEndFrame(endFrame);
}
