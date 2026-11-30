// MultiFractal.h -- SWG terrain "multi fractal" (MFRC): seeded Perlin noise summed over octaves.
#ifndef SWG_SHARED_TERRAIN_MULTIFRACTAL_H
#define SWG_SHARED_TERRAIN_MULTIFRACTAL_H

#include "RandomGenerator.h"
#include <cstdint>

namespace swg { namespace terrain {

// Numerical Recipes ran1 variant: the sharedRandom RandomGenerator (src/shared/random; same
// algorithm, layout and NDIV divide).
using ::RandomGenerator;

class MultiFractal
{
public:
    enum CombinationRule { CR_add, CR_multiply, CR_crest, CR_turbulence, CR_crestClamp, CR_turbulenceClamp, CR_COUNT };

    MultiFractal();
    void setSeed(uint32_t seed);
    void setScale(float x, float y)
    {
        scaleX_ = x;
        scaleY_ = y;
    }
    void setOffset(float x, float y)
    {
        offsetX_ = x;
        offsetY_ = y;
    }
    void setNumberOfOctaves(int n)
    {
        octaves_ = n;
        initTotalAmplitude();
    }
    void setFrequency(float f) { frequency_ = f; }
    // recomputes the stored 1/sum(amplitude^i); setNumberOfOctaves does NOT, so the octave count the sum was
    // last computed with is remembered separately (ooOctaves_) for the *Original evaluators
    void setAmplitude(float a)
    {
        amplitude_ = a;
        ooOctaves_ = octaves_;
        initTotalAmplitude();
    }
    void setBias(bool use, float bias)
    {
        useBias_ = use;
        bias_ = bias;
    }
    void setGain(bool use, float gain)
    {
        useGain_ = use;
        gain_ = gain;
    }
    void setCombinationRule(CombinationRule r) { rule_ = r; }

    uint32_t seed() const { return seed_; }
    // the parameters as the file reader stored them (the differential test of the FORM MFRC reader compares them with the fields of the original object)
    float scaleX() const { return scaleX_; }
    float scaleY() const { return scaleY_; }
    float offsetX() const { return offsetX_; }
    float offsetY() const { return offsetY_; }
    float frequency() const { return frequency_; }
    float amplitude() const { return amplitude_; }
    bool useBias() const { return useBias_; }
    float bias() const { return bias_; }
    bool useGain() const { return useGain_; }
    float gain() const { return gain_; }
    // raw noise tables (p: 514 ints, g2: 514 x 2 floats, g1: 514 floats) for the layout / differential tests
    const int *rawP() const { return p_; }
    const float *rawG1() const { return g1_; }
    const float *rawG2() const { return &g2_[0][0]; }
    int octaves() const { return octaves_; }
    CombinationRule rule() const { return rule_; }

    // the equality FractalGroup uses to share identical fractals: the seed, the octave count, the combination rule and the
    // flags compare exactly, every float parameter within 1e-5 of this object's value, in the original's order.
    // The frequency and amplitude only count with more than one octave, the bias / gain only when enabled.
    bool operator==(const MultiFractal &other) const;

    float getValue(float x) const;                  // 1D (river width modulation)
    float getValue(float x, float y) const;         // 2D, result in [0,1] for add/multiply rules

    // NoiseGenerator::getValue(x, y) and the evaluation inside MultiFractal::getValueCache, replayed in the original's
    // x87 evaluation order: values the code stores to memory are rounded to float, everything else stays in the x87 register type X
    // (double = precision control 53, float = precision control 24). The returned value is the UNROUNDED register result; `*stored`
    // receives the float the original writes into its per-pole cache entry (a later cache hit returns that float).
    template <class X> X noise2Original(float x, float y) const;
    // NoiseGenerator::init(seed) replayed at register precision X (the gradient normalisation 1/sqrt(x*x+y*y) stays in the x87 register
    // so the tables depend on the precision control the original was loaded under); overwrites the tables built by setSeed().
    template <class X> void setSeedOriginal(uint32_t seed);
    // NoiseGenerator::getValue(x) and MultiFractal::getValue(x) with the add / multiply 1D rule (river width
    // modulation); the result of the bias / gain tail follows the original: the rule's register value is stored to float first.
    template <class X> X noise1Original(float x) const;
    template <class X> X value1Original(float x) const;
    template <class X> X valueOriginal(float x, float y, float *stored) const;

private:
    float noise1(float x) const;
    float noise2(float x, float y) const;
    void initTotalAmplitude();
    float applyBiasGain(float v) const;

    enum { B = 256, BM = 255 };
    uint32_t seed_ = 0;
    float scaleX_ = 0.01f, scaleY_ = 0.01f, offsetX_ = 0, offsetY_ = 0;
    int octaves_ = 2;
    int ooOctaves_ = 2;
    float frequency_ = 4.0f, amplitude_ = 0.5f, ooTotalAmplitude_ = 1.0f;
    bool useBias_ = false;
    float bias_ = 0.5f;
    bool useGain_ = false;
    float gain_ = 0.7f;
    bool useSin_ = false;
    CombinationRule rule_ = CR_add;
    int   p_[B + B + 2];
    float g2_[B + B + 2][2];
    float g1_[B + B + 2];
};

}} // namespace swg::terrain

#endif
