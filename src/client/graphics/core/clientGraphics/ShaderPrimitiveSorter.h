// ShaderPrimitiveSorter.h -- ShaderPrimitiveSorter and its Phase class.
//
// A static class: the appearances hand it ShaderPrimitives (add*), it files each one into a Phase by the phase index of the primitive's
// StaticShader, and at popCell (or at the next pushCell for early phases) every phase is sorted, drawn and cleared.  Drawing means:
// Graphics::setLights, ShaderPrimitive::prepareToDraw, Graphics::setAlphaFadeOpacity, then for every pass of the shader
// Graphics::setStaticShader(shader, pass) + ShaderPrimitive::draw.
//
// A Phase (0x24 bytes, vector element of ms_phase) sorts by performance (introsort) or as a painter (stable_sort, descending depth).  Two
// further introsort instantiations of the original that nothing references (dead code) are not included.  The phase draw times are
// D_beforeNextPush / D_beforeCurrentPop; the sorter keeps its own reference on the default environment texture.
// Seams: Light (the sorter reads three fields at their original offsets, see LightSortFields below) and
// CellProperty (environment texture, fog and three enter / leave callbacks, CellPropertyHooks).
#ifndef SWG_CLIENT_GRAPHICS_CORE_SHADERPRIMITIVESORTER_H
#define SWG_CLIENT_GRAPHICS_CORE_SHADERPRIMITIVESORTER_H

#include "Tag.h"
#include "Vector.h"

#include <bitset>
#include <cstdint>
#include <vector>

class Camera;
class CellProperty;
class Light;
class PackedArgb;
class ShaderPrimitive;
class StaticShader;
class Texture;

// The sorter touches exactly three fields of the Light class (original offsets from enableLight /
// disableLight): +0x11c "affects shaders without precalculated vertex lighting", +0x11d "affects shaders with precalculated vertex
// lighting", +0x120 the index inside the sorter's light list (-1 when not enabled).
struct LightSortFields
{
    static const int OffsetAffectsWithoutPrecalculated = 0x11c;
    static const int OffsetAffectsWithPrecalculated = 0x11d;
    static const int OffsetListIndex = 0x120;
    static bool affectsWithoutPrecalculated(const Light &light);
    static bool affectsWithPrecalculated(const Light &light);
    static int &listIndex(const Light &light);
};

class ShaderPrimitiveSorter
{
public:
    enum
    {
        MAX_NUMBER_OF_LIGHTS = 32
    };

    enum Sort
    {
        S_unknown,      // no sorting, no key (FIFO draw order)
        S_performance,  // by shader implementation / template / vertex buffer / texture
        S_fifo,
        S_painters      // back to front by getDepthSquaredSortKey
    };

    enum DrawTime
    {
        D_unknown,
        D_beforeNextPush,
        D_beforeCurrentPop
    };

    typedef std::vector<const Light *> LightList;
    typedef std::bitset<MAX_NUMBER_OF_LIGHTS> LightBitSet;

    typedef bool (*BelowTransparentWaterFunction)(const Vector &position_w);
    typedef const StaticShader &(*PrepareToViewOverrideFunction)(const ShaderPrimitive &shaderPrimitive);

    // Access to the sharedObject CellProperty: environment texture, fog and the three callbacks the sorter fires.
    struct CellPropertyHooks
    {
        const Texture *(*getEnvironmentTexture)(const CellProperty &cell);          // *(cell + 0x40)
        bool           (*isFogEnabled)(const CellProperty &cell);
        const PackedArgb &(*getFogColor)(const CellProperty &cell);
        float          (*getFogDensity)(const CellProperty &cell);
        void           (*callbackPushed)(CellProperty &cell);                       // trigger of the callback list at +0x58
        void           (*callbackLeft)(CellProperty &cell);
        void           (*callbackPopped)(CellProperty &cell);
    };

public:
    static void install(int numberOfPhases);
    // install with the default environment texture (a counted reference the sorter releases in remove) supplied by the caller
    static void install(int numberOfPhases, const Texture *defaultEnvironmentTexture);
    static bool isInstalled();

    static void setPhase(Tag tag, int index);
    static int  getPhase(Tag tag);
    static void setPhaseSort(int phase, Sort sort);
    static void setPhaseDrawTime(int phase, DrawTime drawTime);

    static void setCurrentCamera(const Camera &camera);
    static void clearCurrentCamera();
    static const Camera &getCurrentCamera();
    static bool hasCurrentCamera();
    static const Vector &getCurrentCameraPosition();

    static void enableLight(const Light &light);
    static void disableLight(const Light &light);
    static void add(const ShaderPrimitive &shaderPrimitive);
    static void add(const ShaderPrimitive &shaderPrimitive, int phase);
    static void add(const ShaderPrimitive &shaderPrimitive, const LightBitSet &lightBitSet);
    static void addWithAlphaFadeOpacity(const ShaderPrimitive &shaderPrimitive, bool enableOpaque, float opaqueAlpha, bool enableAlpha, float alphaAlpha);

    static const LightList   &getLightList()                                                  { return ms_lightList; }
    static const LightBitSet &getLightsAffectingShadersWithoutPrecalculatedVertexLighting()   { return ms_lightsWithout; }
    static const LightBitSet &getLightsAffectingShadersWithPrecalculatedVertexLighting()      { return ms_lightsWith; }

    static void pushCell(const Texture *environmentTexture, bool fogEnabled, float fogDensity, const PackedArgb &fogColor);
    static void pushCell(CellProperty &cellProperty);
    static void popCell();

    static void setPrepareToViewOverrideFunction(PrepareToViewOverrideFunction function);
    static void setBelowTransparentWaterFunctionAndPhases(BelowTransparentWaterFunction function, int belowTransparentWaterTestPhase,
                                                          int belowTransparentWaterPhase, int aboveWaterPhase);

    static void setCellPropertyHooks(const CellPropertyHooks *hooks);               // seam

    // ---- test / diagnostics support (observe the sorter without touching the plugin) ----
    static int  getNumberOfPhases();
    static int  getPhaseNodeCount(int phase);                  // nodes currently queued in a phase (after the current cell's stack offset)
    static int  getNumberOfAdds();                             // diagnostics: primitives handed to add() since resetNumberOfAdds()
    static void resetNumberOfAdds();
    static bool isPopped();

private:
    class Phase;
    friend class Phase;

    static void remove();
    static void setLights(const LightBitSet &lightBitSet);
    static void pushCell(CellProperty *cellProperty, const Texture *environmentTexture, bool fogEnabled, float fogDensity, const PackedArgb &fogColor);
    static const StaticShader &defaultPrepareToView(const ShaderPrimitive &shaderPrimitive);

    typedef std::vector<Phase> Phases;
    static Phases      ms_phase;
    static LightList   ms_lightList;
    static LightBitSet ms_lightsWithout;
    static LightBitSet ms_lightsWith;
    static int         s_numberOfAdds;
};

#endif
