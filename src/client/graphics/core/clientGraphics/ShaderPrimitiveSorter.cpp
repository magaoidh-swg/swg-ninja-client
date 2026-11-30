// see ShaderPrimitiveSorter.h for the function map
// ShaderPrimitiveSorter.cpp
//
// Static state of the original (data addresses):
//   aboveWaterPhase belowTransparentWaterPhase belowTransparentWaterTestPhase belowFunction
//   prepareToView function lightListStackOffset (vector<int>) activeLightList environmentTextures
//   default environment texture phase map (map<Tag,int>) phases (vector<Phase>, 0x24 bytes each)
//   cell stack (vector<CellProperty*>) cell fog stack (vector<{bool,float,PackedArgb}>, 12 bytes)
//   camera position current camera lights affecting shaders with precalculated vertex lighting
//   lights affecting shaders without light list performance sort function popped (init 1)
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/RenderCpuStatistics.h"   // SWG_W33_01_STATS
#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"
#include "Colors.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "StaticShader.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <stdexcept>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// ======================================================================================================================
// LightSortFields (the three Light fields the sorter reads by offset; Light itself lives in renderWorld)
// ======================================================================================================================
bool LightSortFields::affectsWithoutPrecalculated(const Light &light)
{
    return *(reinterpret_cast<const unsigned char *>(&light) + OffsetAffectsWithoutPrecalculated) != 0;
}

bool LightSortFields::affectsWithPrecalculated(const Light &light)
{
    return *(reinterpret_cast<const unsigned char *>(&light) + OffsetAffectsWithPrecalculated) != 0;
}

int &LightSortFields::listIndex(const Light &light)
{
    return *reinterpret_cast<int *>(const_cast<unsigned char *>(reinterpret_cast<const unsigned char *>(&light)) + OffsetListIndex);
}

// ======================================================================================================================
// state
// ======================================================================================================================
namespace
{
    // 10 dwords (0x28 bytes): see Phase::add / addWithAlphaFadeOpacity and the key functions.
    struct Node
    {
        const StaticShader    *shader;           // +0x00
        const ShaderPrimitive *primitive;        // +0x04
        unsigned char          alphaFadeEnabled; // +0x08
        unsigned char          pad[3];
        float                  alphaFadeOpacity; // +0x0c
        int                    shaderImplementationKey; // 0x10 performance key: shader implementation sort key
        int                    shaderTemplateKey;       // 0x14  shader template sort key
        int                    vertexBufferKey;         // +0x18                  primitive vertex buffer sort key
        int                    textureKey;              // 0x1c  texture sort key
        float                  depthKey;         // +0x20 painters key: primitive depth squared
        unsigned int           lightBits;        // +0x24
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Node) == 0x28, "Phase node is 10 dwords");

    struct CellFog
    {
        bool       enabled;
        float      density;
        PackedArgb color;
    };

    typedef ShaderPrimitiveSorter::LightBitSet LightBitSet;

    std::map<Tag, int>                   s_phaseMap;
    const Camera                        *s_currentCamera = nullptr;
    Vector                               s_currentCameraPosition;
    std::vector<int>                     s_lightListStackOffset;
    std::vector<const Light *>           s_activeLightList;
    std::vector<const Texture *>         s_environmentTextures;
    const Texture                       *s_defaultEnvironmentTexture = nullptr;
    std::vector<CellFog>                 s_cellFog;
    std::vector<CellProperty *>          s_cellStack;
    ShaderPrimitiveSorter::PrepareToViewOverrideFunction s_prepareToView = nullptr;
    ShaderPrimitiveSorter::BelowTransparentWaterFunction s_belowFunction = nullptr;
    int                                  s_belowTestPhase = 0;
    int                                  s_belowPhase = 0;
    int                                  s_abovePhase = 0;
    bool                                 s_popped = true;                           // initial value 1 in the image
    bool                                 s_installed = false;
    const ShaderPrimitiveSorter::CellPropertyHooks *s_cellHooks = nullptr;
}

ShaderPrimitiveSorter::LightList   ShaderPrimitiveSorter::ms_lightList;
int ShaderPrimitiveSorter::s_numberOfAdds = 0;
int ShaderPrimitiveSorter::getNumberOfAdds() { return s_numberOfAdds; }
void ShaderPrimitiveSorter::resetNumberOfAdds() { s_numberOfAdds = 0; }
ShaderPrimitiveSorter::LightBitSet ShaderPrimitiveSorter::ms_lightsWithout;
ShaderPrimitiveSorter::LightBitSet ShaderPrimitiveSorter::ms_lightsWith;

// ======================================================================================================================
// Phase
// ======================================================================================================================
namespace
{
    // comparator: lexicographic over +0x10, +0x14, +0x18, +0x1c
    bool performanceLess(const Node &a, const Node &b)
    {
        if (a.shaderImplementationKey < b.shaderImplementationKey) return true;
        if (b.shaderImplementationKey < a.shaderImplementationKey) return false;
        if (a.shaderTemplateKey < b.shaderTemplateKey) return true;
        if (b.shaderTemplateKey < a.shaderTemplateKey) return false;
        if (a.vertexBufferKey < b.vertexBufferKey) return true;
        if (b.vertexBufferKey < a.vertexBufferKey) return false;
        return a.textureKey < b.textureKey;
    }

    // painters comparator: `val.key > first.key` (fcomp): larger depth first
    bool paintersLess(const Node &a, const Node &b) { return a.depthKey > b.depthKey; }
}

class ShaderPrimitiveSorter::Phase
{
public:
    typedef void (*SortFunction)(Phase &phase);
    typedef void (*KeyFunction)(Node &node);

    Phase() : drawTime(0), sort(&noSort), key(&noKey) { stack.push_back(0); }
    ~Phase() {}

    int                drawTime;                                                 // +0x00
    SortFunction       sort;                                                     // +0x04
    KeyFunction        key;                                                      // +0x08
    std::vector<Node>  nodes;                                                    // +0x0c
    std::vector<int>   stack;                                                    // +0x18

    static void noSort(Phase &) {}
    static void noKey(Node &) {}

    static void performanceKey(Node &node)
    {
        node.shaderImplementationKey = node.shader->getShaderImplementationSortKey();
        node.shaderTemplateKey = node.shader->getShaderTemplateSortKey();
        node.vertexBufferKey = node.primitive->getVertexBufferSortKey();
        node.textureKey = node.shader->getTextureSortKey();
    }

    // the depth comes back on the x87 stack and is stored as a float
    static void paintersKey(Node &node) { node.depthKey = node.primitive->getDepthSquaredSortKey(); }

    // STLport introsort of [begin + stack.back, end).  Not stable, so the exact algorithm is reproduced (StlportSort.h).
    static void performanceSort(Phase &phase)
    {
        Node *first = phase.nodes.data() + phase.stack.back();
        Node *last = phase.nodes.data() + phase.nodes.size();
        StlportSort::sort(first, last, &performanceLess);
    }

    // STLport stable_sort.  A stable sort is fully determined by its ordering, so std::stable_sort gives the
    // identical permutation.
    static void paintersSort(Phase &phase)
    {
        Node *first = phase.nodes.data() + phase.stack.back();
        Node *last = phase.nodes.data() + phase.nodes.size();
        std::stable_sort(first, last, &paintersLess);
    }

    void setSort(ShaderPrimitiveSorter::Sort s)
    {
        switch (s)
        {
            case ShaderPrimitiveSorter::S_unknown:     sort = &noSort;          key = &noKey;          break;
            case ShaderPrimitiveSorter::S_performance: sort = &performanceSort; key = &performanceKey; break;
            case ShaderPrimitiveSorter::S_fifo:        sort = &noSort;          key = &noKey;          break;
            case ShaderPrimitiveSorter::S_painters:    sort = &paintersSort;    key = &paintersKey;    break;
        }
    }

    void add(const ShaderPrimitive &primitive, const StaticShader &shader, const LightBitSet &bits)
    {
        Node node;
        std::memset(&node, 0, sizeof(node));
        node.shader = &shader;
        node.primitive = &primitive;
        node.alphaFadeEnabled = 0;
        // opaque -> 0.0f, otherwise 1.0f
        node.alphaFadeOpacity = shader.getStaticShaderTemplate().isOpaqueSolid() ? 0.0f : 1.0f;
        node.lightBits = static_cast<unsigned int>(bits.to_ulong());
        (*key)(node);
        nodes.push_back(node);
    }

    void addWithFade(const ShaderPrimitive &primitive, const StaticShader &shader, float opacity, const LightBitSet &bits)
    {
        Node node;
        std::memset(&node, 0, sizeof(node));
        node.shader = &shader;
        node.primitive = &primitive;
        node.alphaFadeEnabled = 1;
        node.alphaFadeOpacity = opacity;
        node.lightBits = static_cast<unsigned int>(bits.to_ulong());
        (*key)(node);
        nodes.push_back(node);
    }

    void draw()
    {
        Node *end = nodes.data() + nodes.size();
        RenderCpuStatistics::addSorterNodes(static_cast<int>(end - (nodes.data() + stack.back())));   // statistics only
        for (Node *n = nodes.data() + stack.back(); n != end; ++n)
        {
            const StaticShader *shader = n->shader;
            const ShaderPrimitive *primitive = n->primitive;
            const float opacity = n->alphaFadeOpacity;
            const bool fade = n->alphaFadeEnabled != 0;
            const int passes = shader->getNumberOfPasses();
            { const RenderCpuStatistics::PartScope part("draw.setLights"); ShaderPrimitiveSorter::setLights(LightBitSet(n->lightBits)); }
            { const RenderCpuStatistics::PartScope part("draw.prepareToDraw", RenderCpuStatistics::classOf(*primitive)); primitive->prepareToDraw(); }
            { const RenderCpuStatistics::PartScope part("draw.setAlphaFadeOpacity"); Graphics::setAlphaFadeOpacity(fade, opacity); }
            for (int pass = 0; pass < passes; ++pass)
            {
                { const RenderCpuStatistics::PartScope part("draw.setStaticShader"); Graphics::setStaticShader(*shader, pass); }
                { const RenderCpuStatistics::PartScope part("draw.draw", RenderCpuStatistics::classOf(*primitive)); primitive->draw(); }
            }
        }
        Graphics::setAlphaFadeOpacity(false, 1.0f);
    }

    // drop the nodes above the current cell's offset
    void clear()
    {
        nodes.resize(static_cast<size_t>(stack.back()));
    }

    void pushCell()
    {
        if (drawTime == ShaderPrimitiveSorter::D_beforeNextPush)
        {
            (*sort)(*this);
            draw();
            clear();
        }
        stack.push_back(static_cast<int>(nodes.size()));
    }

    void popCell()
    {
        { const RenderCpuStatistics::PartScope part("sorter.sort"); (*sort)(*this); }
        draw();
        clear();
        stack.pop_back();
    }
};

ShaderPrimitiveSorter::Phases ShaderPrimitiveSorter::ms_phase;

namespace
{
    const Tag TAG_ENVM = 0x454e564d;   // 'ENVM' global environment texture (push 0x454e564d)

    void requireInstalled(const char *where)
    {
        if (!s_installed)
            Fatal("ShaderPrimitiveSorter::%s: not installed", where);
    }

    void requireCellHooks(const char *where)
    {
        if (!s_cellHooks)
            Fatal("ShaderPrimitiveSorter::%s: CellProperty hooks not registered (UNIMPLEMENTED: CellProperty is not reconstructed)", where);
    }
}

// ----------------------------------------------------------------------------------------------------------------------
void ShaderPrimitiveSorter::install(int numberOfPhases)
{
    install(numberOfPhases, TextureList::fetchDefaultEnvironmentTexture());
}

void ShaderPrimitiveSorter::install(int numberOfPhases, const Texture *defaultEnvironmentTexture)
{
    ms_phase.resize(static_cast<size_t>(numberOfPhases));
    // the performance sort function pointer defaults to -- Phase::performanceSort
    s_lightListStackOffset.push_back(0);
    s_defaultEnvironmentTexture = defaultEnvironmentTexture;
    s_environmentTextures.push_back(s_defaultEnvironmentTexture);
    CellFog fog;
    fog.enabled = false;
    fog.density = 0.0f;
    fog.color = PackedArgb::solidWhite;
    s_cellFog.push_back(fog);
    s_prepareToView = &ShaderPrimitiveSorter::defaultPrepareToView;
    s_installed = true;
    ExitChain::add(&ShaderPrimitiveSorter::remove, "ShaderPrimitiveSorter::remove");
}

bool ShaderPrimitiveSorter::isInstalled() { return s_installed; }

// The original only erases the empty tail of the environment texture vector and releases the default environment texture; its static
// containers are destroyed by atexit handlers.  This version also resets every table so the sorter can be installed again.
void ShaderPrimitiveSorter::remove()
{
    if (s_defaultEnvironmentTexture)
        s_defaultEnvironmentTexture->release();
    s_defaultEnvironmentTexture = nullptr;
    s_environmentTextures.clear();
    s_cellFog.clear();
    s_cellStack.clear();
    s_lightListStackOffset.clear();
    s_activeLightList.clear();
    ms_lightList.clear();
    ms_lightsWith.reset();
    ms_lightsWithout.reset();
    ms_phase.clear();
    s_phaseMap.clear();
    s_currentCamera = nullptr;
    s_prepareToView = nullptr;
    s_belowFunction = nullptr;
    s_belowTestPhase = s_belowPhase = s_abovePhase = 0;
    s_popped = true;
    s_installed = false;
}

// insert or overwrite
void ShaderPrimitiveSorter::setPhase(Tag tag, int index) { s_phaseMap[tag] = index; }

// exact match; an unknown tag reads the value slot of the map header node (never written: 0)
int ShaderPrimitiveSorter::getPhase(Tag tag)
{
    const std::map<Tag, int>::const_iterator i = s_phaseMap.find(tag);
    return i != s_phaseMap.end() ? i->second : 0;
}

void ShaderPrimitiveSorter::setPhaseSort(int phase, Sort sort)
{
    requireInstalled("setPhaseSort");
    ms_phase.at(static_cast<size_t>(phase)).setSort(sort);
}

void ShaderPrimitiveSorter::setPhaseDrawTime(int phase, DrawTime drawTime)
{
    requireInstalled("setPhaseDrawTime");
    ms_phase.at(static_cast<size_t>(phase)).drawTime = static_cast<int>(drawTime);
}

// ----------------------------------------------------------------------------------------------------------------------
void ShaderPrimitiveSorter::setCurrentCamera(const Camera &camera)
{
    s_currentCamera = &camera;
    s_currentCameraPosition = camera.getTransform_o2w().getPosition_p();
}

void ShaderPrimitiveSorter::clearCurrentCamera() { s_currentCamera = nullptr; }

const Camera &ShaderPrimitiveSorter::getCurrentCamera()
{
    if (!s_currentCamera)
        Fatal("ShaderPrimitiveSorter::getCurrentCamera: no current camera");
    return *s_currentCamera;
}

bool ShaderPrimitiveSorter::hasCurrentCamera() { return s_currentCamera != nullptr; }

const Vector &ShaderPrimitiveSorter::getCurrentCameraPosition() { return s_currentCameraPosition; }

// ----------------------------------------------------------------------------------------------------------------------
void ShaderPrimitiveSorter::enableLight(const Light &light)
{
    int index = LightSortFields::listIndex(light);
    if (index < 0)
    {
        index = static_cast<int>(ms_lightList.size()) - s_lightListStackOffset.back();
        if (index >= MAX_NUMBER_OF_LIGHTS)
            return;
        ms_lightList.push_back(&light);
        LightSortFields::listIndex(light) = index;
    }
    if (LightSortFields::affectsWithoutPrecalculated(light))
        ms_lightsWithout.set(static_cast<size_t>(index));                    // bitset::set throws out_of_range for >= 32
    if (LightSortFields::affectsWithPrecalculated(light))
        ms_lightsWith.set(static_cast<size_t>(index));
}

void ShaderPrimitiveSorter::disableLight(const Light &light)
{
    const int index = LightSortFields::listIndex(light);
    if (index >= 0)
    {
        ms_lightsWithout.reset(static_cast<size_t>(index));
        ms_lightsWith.reset(static_cast<size_t>(index));
    }
}

void ShaderPrimitiveSorter::setLights(const LightBitSet &lightBitSet)
{
    s_activeLightList.clear();
    const int base = s_lightListStackOffset.back();
    const int count = static_cast<int>(ms_lightList.size()) - base;
    for (int i = 0; i < count; ++i)
        if (lightBitSet.test(static_cast<size_t>(i & 0x1f)))
            s_activeLightList.push_back(ms_lightList[static_cast<size_t>(base + i)]);
    Graphics::setLights(s_activeLightList);
}

// ----------------------------------------------------------------------------------------------------------------------
const StaticShader &ShaderPrimitiveSorter::defaultPrepareToView(const ShaderPrimitive &shaderPrimitive)
{
    return shaderPrimitive.prepareToView();
}

void ShaderPrimitiveSorter::setPrepareToViewOverrideFunction(PrepareToViewOverrideFunction function)
{
    s_prepareToView = function ? function : &ShaderPrimitiveSorter::defaultPrepareToView;
}

// New code, no original counterpart: an override is installed (the UI's object viewers), so a node's static shader may not be its primitive's own
bool ShaderPrimitiveSorter::hasPrepareToViewOverride()
{
    return s_prepareToView != nullptr && s_prepareToView != &ShaderPrimitiveSorter::defaultPrepareToView;
}

void ShaderPrimitiveSorter::setBelowTransparentWaterFunctionAndPhases(BelowTransparentWaterFunction function, int belowTransparentWaterTestPhase,
                                                                      int belowTransparentWaterPhase, int aboveWaterPhase)
{
    s_belowFunction = function;
    s_belowTestPhase = belowTransparentWaterTestPhase;
    s_belowPhase = belowTransparentWaterPhase;
    s_abovePhase = aboveWaterPhase;
}

void ShaderPrimitiveSorter::setCellPropertyHooks(const CellPropertyHooks *hooks) { s_cellHooks = hooks; }

// ----------------------------------------------------------------------------------------------------------------------
namespace
{
    // the phase a primitive of `phase` goes to when the below/above transparent water test applies
    int waterPhase(const ShaderPrimitive &primitive, int phase)
    {
        if (s_belowFunction && phase == s_belowTestPhase)
        {
            const Vector position = primitive.getPosition_w();
            phase = (*s_belowFunction)(position) ? s_belowPhase : s_abovePhase;
        }
        return phase;
    }
}

void ShaderPrimitiveSorter::add(const ShaderPrimitive &shaderPrimitive)
{
    const RenderCpuStatistics::PartScope part("sorter.add", RenderCpuStatistics::classOf(shaderPrimitive));   // measurement only
    ++s_numberOfAdds;                                                        // (diagnostics counter)
    const StaticShader &shader = (*s_prepareToView)(shaderPrimitive);
    if (!shader.isValid())
        return;
    const int phase = waterPhase(shaderPrimitive, shader.getPhase());
    const LightBitSet &bits = shader.containsPrecalculatedVertexLighting() ? ms_lightsWith : ms_lightsWithout;
    ms_phase[static_cast<size_t>(phase)].add(shaderPrimitive, shader, bits);
}

void ShaderPrimitiveSorter::add(const ShaderPrimitive &shaderPrimitive, int phase)
{
    ++s_numberOfAdds;
    const StaticShader &shader = (*s_prepareToView)(shaderPrimitive);
    const LightBitSet &bits = shader.containsPrecalculatedVertexLighting() ? ms_lightsWith : ms_lightsWithout;
    ms_phase[static_cast<size_t>(phase)].add(shaderPrimitive, shader, bits);
}

void ShaderPrimitiveSorter::add(const ShaderPrimitive &shaderPrimitive, const LightBitSet &lightBitSet)
{
    ++s_numberOfAdds;
    const StaticShader &shader = (*s_prepareToView)(shaderPrimitive);
    ms_phase[static_cast<size_t>(shader.getPhase())].add(shaderPrimitive, shader, lightBitSet);
}

void ShaderPrimitiveSorter::addWithAlphaFadeOpacity(const ShaderPrimitive &shaderPrimitive, bool enableOpaque, float opaqueAlpha, bool enableAlpha, float alphaAlpha)
{
    const RenderCpuStatistics::PartScope part("sorter.addWithFade", RenderCpuStatistics::classOf(shaderPrimitive));   // measurement only
    ++s_numberOfAdds;
    const StaticShader &shader = (*s_prepareToView)(shaderPrimitive);
    if (!shader.isValid())
        return;

    int phase = shader.getPhase();
    float opacity = 1.0f;
    const bool precalculated = shader.containsPrecalculatedVertexLighting();
    const LightBitSet &bits = precalculated ? ms_lightsWith : ms_lightsWithout;

    if (phase == 2)
    {
        if (!enableOpaque)
        {
            ms_phase[2].add(shaderPrimitive, shader, bits);
            return;
        }
        phase = 5;
        opacity = opaqueAlpha;
    }
    else if (phase == 5)
    {
        if (!enableAlpha)
        {
            ms_phase[5].add(shaderPrimitive, shader, bits);
            return;
        }
        opacity = alphaAlpha;
    }

    phase = waterPhase(shaderPrimitive, phase);
    ms_phase[static_cast<size_t>(phase)].addWithFade(shaderPrimitive, shader, opacity, bits);
}

// ----------------------------------------------------------------------------------------------------------------------
void ShaderPrimitiveSorter::pushCell(CellProperty *cellProperty, const Texture *environmentTexture, bool fogEnabled, float fogDensity, const PackedArgb &fogColor)
{
    if (!s_popped && !s_cellStack.empty() && s_cellStack.back() != nullptr)
    {
        requireCellHooks("pushCell");
        s_cellHooks->callbackLeft(*s_cellStack.back());
    }
    {
        const RenderCpuStatistics::Scope scope(RenderCpuStatistics::S_sorterDraw);   // statistics only
        for (size_t i = 0; i < ms_phase.size(); ++i)
            ms_phase[i].pushCell();
    }

    s_environmentTextures.push_back(environmentTexture ? environmentTexture : s_defaultEnvironmentTexture);
    CellFog fog;
    fog.enabled = fogEnabled;
    fog.density = fogDensity;
    fog.color = fogColor;
    s_cellFog.push_back(fog);

    Graphics::setGlobalTexture(TAG_ENVM, *s_environmentTextures.back());
    Graphics::setFog(fogEnabled, fogDensity, fogColor);

    s_lightListStackOffset.push_back(static_cast<int>(ms_lightList.size()));
    ms_lightsWith.reset();
    ms_lightsWithout.reset();

    s_cellStack.push_back(cellProperty);
    if (cellProperty)
    {
        requireCellHooks("pushCell");
        s_cellHooks->callbackPushed(*cellProperty);
    }
    s_popped = false;
}

void ShaderPrimitiveSorter::pushCell(const Texture *environmentTexture, bool fogEnabled, float fogDensity, const PackedArgb &fogColor)
{
    pushCell(nullptr, environmentTexture, fogEnabled, fogDensity, fogColor);
}

void ShaderPrimitiveSorter::pushCell(CellProperty &cellProperty)
{
    requireCellHooks("pushCell(CellProperty)");
    const Texture *environmentTexture = s_cellHooks->getEnvironmentTexture(cellProperty);
    const PackedArgb &fogColor = s_cellHooks->getFogColor(cellProperty);
    const float fogDensity = s_cellHooks->getFogDensity(cellProperty);
    const bool fogEnabled = s_cellHooks->isFogEnabled(cellProperty);
    pushCell(&cellProperty, environmentTexture, fogEnabled, fogDensity, fogColor);
}

void ShaderPrimitiveSorter::popCell()
{
    if (!s_popped && !s_cellStack.empty() && s_cellStack.back() != nullptr)
    {
        requireCellHooks("popCell");
        s_cellHooks->callbackLeft(*s_cellStack.back());
    }
    {
        const RenderCpuStatistics::Scope scope(RenderCpuStatistics::S_sorterDraw);   // statistics only
        for (size_t i = 0; i < ms_phase.size(); ++i)
            ms_phase[i].popCell();
    }

    s_environmentTextures.pop_back();
    Graphics::setGlobalTexture(TAG_ENVM, *s_environmentTextures.back());
    s_cellFog.pop_back();
    const CellFog &fog = s_cellFog.back();
    Graphics::setFog(fog.enabled, fog.density, fog.color);

    s_activeLightList.clear();
    Graphics::setLights(s_activeLightList);

    const int base = s_lightListStackOffset.back();
    for (size_t i = static_cast<size_t>(base); i < ms_lightList.size(); ++i)
        LightSortFields::listIndex(*ms_lightList[i]) = -1;
    ms_lightList.resize(static_cast<size_t>(base));
    s_lightListStackOffset.pop_back();
    ms_lightsWith.reset();
    ms_lightsWithout.reset();

    if (s_cellStack.back() != nullptr)
    {
        requireCellHooks("popCell");
        s_cellHooks->callbackPopped(*s_cellStack.back());
    }
    s_cellStack.pop_back();
    s_popped = true;
}

// ----------------------------------------------------------------------------------------------------------------------
int ShaderPrimitiveSorter::getNumberOfPhases() { return static_cast<int>(ms_phase.size()); }

int ShaderPrimitiveSorter::getPhaseNodeCount(int phase)
{
    const Phase &p = ms_phase.at(static_cast<size_t>(phase));
    return static_cast<int>(p.nodes.size()) - p.stack.back();
}

bool ShaderPrimitiveSorter::isPopped() { return s_popped; }
