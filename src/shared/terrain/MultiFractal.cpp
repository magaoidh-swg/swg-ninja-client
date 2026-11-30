// MultiFractal.cpp -- see MultiFractal.h.
#include "MultiFractal.h"
#include "X87.h"
#include "X87Precision.h"
#include <cmath>

namespace swg { namespace terrain {

MultiFractal::MultiFractal()
{
    setSeed(0);
    initTotalAmplitude();
}

void MultiFractal::setSeed(uint32_t seed)
{
    seed_ = seed;
    RandomGenerator rnd(seed);
    int i, j, k;
    for (i = 0; i < B; i++)
    {
        p_[i] = i;
        g1_[i] = (float)(int)(rnd.random() % (B + B) - B) * 0.00390625f;
        for (j = 0; j < 2; j++)
            g2_[i][j] = (float)(int)(rnd.random() % (B + B) - B) * 0.00390625f;
        // binary: f = 1.0 / sqrt(x*x + y*y) (stored as float); x *= f; y *= f
        const float inv = (float)(1.0 / std::sqrt((double)g2_[i][0] * g2_[i][0] + (double)g2_[i][1] * g2_[i][1]));
        g2_[i][0] = inv * g2_[i][0];
        g2_[i][1] = inv * g2_[i][1];
    }
    while (--i)
    {
        k = p_[i];
        j = rnd.random() % B;
        p_[i] = p_[j];
        p_[j] = k;
    }
    for (i = 0; i < B + 2; i++)
    {
        p_[B + i] = p_[i];
        g1_[B + i] = g1_[i];
        for (j = 0; j < 2; j++) g2_[B + i][j] = g2_[i][j];
    }
}

void MultiFractal::initTotalAmplitude()
{
    float total = 0.0f, amp = 1.0f;
    for (int i = 0; i < octaves_; ++i, amp *= amplitude_) total += amp;
    ooTotalAmplitude_ = 1.0f / total;
}

static inline void setupAxis(double t, int &b0, int &b1, double &r0, double &r1)
{
    int it = (int)t;
    int fl = (t < 0.0 && t != (double)it) ? it - 1 : it;   // floor
    b0 = fl & 0xff;
    b1 = (b0 + 1) & 0xff;
    r0 = t - (double)fl;
    r1 = r0 - 1.0;
}

float MultiFractal::noise1(float x) const
{
    int bx0, bx1;
    double rx0, rx1;
    setupAxis(x, bx0, bx1, rx0, rx1);
    const double sx = (3.0 - (rx0 + rx0)) * rx0 * rx0;
    const double u = rx0 * g1_[p_[bx0]];
    const double v = rx1 * g1_[p_[bx1]];
    return (float)(u + sx * (v - u));
}

float MultiFractal::noise2(float x, float y) const
{
    int bx0, bx1, by0, by1;
    double rx0, rx1, ry0, ry1;
    setupAxis(x, bx0, bx1, rx0, rx1);
    setupAxis(y, by0, by1, ry0, ry1);
    const int i = p_[bx0], j = p_[bx1];
    const int b00 = p_[i + by0], b10 = p_[j + by0], b01 = p_[i + by1], b11 = p_[j + by1];
    const double sx = (3.0 - (rx0 + rx0)) * rx0 * rx0;
    const double sy = (3.0 - (ry0 + ry0)) * ry0 * ry0;
    double u = rx0 * g2_[b00][0] + ry0 * g2_[b00][1];
    double v = rx1 * g2_[b10][0] + ry0 * g2_[b10][1];
    const double a = u + sx * (v - u);
    u = rx0 * g2_[b01][0] + ry1 * g2_[b01][1];
    v = rx1 * g2_[b11][0] + ry1 * g2_[b11][1];
    const double b = u + sx * (v - u);
    return (float)(a + sy * (b - a));
}

float MultiFractal::applyBiasGain(float result) const
{
    double r = result;
    if (useBias_)
        r = std::pow(r, std::log((double)bias_) / std::log(0.5));
    if (useGain_)
    {
        if (r < 0.001) return 0.0f;
        if (r > 0.999) return 1.0f;
        const double p = std::log(1.0 - (double)gain_) / std::log(0.5);
        if (r < 0.5) r = std::pow(2.0 * r, p) * 0.5;
        else r = 1.0 - std::pow(2.0 * (1.0 - r), p) * 0.5;
    }
    return (float)r;
}

static inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static inline double combine(MultiFractal::CombinationRule rule, float n)
{
    switch (rule)
    {
    case MultiFractal::CR_crest:      return 1.0 - std::fabs((double)n);
    case MultiFractal::CR_turbulence: return std::fabs((double)n);
    case MultiFractal::CR_crestClamp: return 1.0 - clamp01(n);
    default:                          return clamp01(n);        // CR_turbulenceClamp
    }
}

float MultiFractal::getValue(float x, float y) const
{
    x *= scaleX_;
    y *= scaleY_;
    float mult = 1.0f, amp = 1.0f, sum = 0.0f, result = 0.0f;
    if (rule_ == CR_add || rule_ == CR_multiply)
    {
        for (int i = 0; i < octaves_; ++i, mult *= frequency_, amp *= amplitude_)
            sum = (float)((double)noise2((float)(((double)x + offsetX_) * mult), (float)(((double)y + offsetY_) * mult)) * amp + sum);
        if (useSin_) sum = (float)std::sin((double)sum + x);
        result = (float)(((double)sum * ooTotalAmplitude_ + 1.0) * 0.5);
    }
    else
    {
        for (int i = 0; i < octaves_; ++i, mult *= frequency_, amp *= amplitude_)
        {
            const float n = noise2((float)(((double)x + offsetX_) * mult), (float)(((double)y + offsetY_) * mult));
            sum = (float)(combine(rule_, n) * amp + sum);
        }
        if (useSin_) sum = (float)std::sin((double)sum + x);
        result = sum * ooTotalAmplitude_;
    }
    return applyBiasGain(result);
}

float MultiFractal::getValue(float x) const
{
    x *= scaleX_;
    float mult = 1.0f, amp = 1.0f, sum = 0.0f, result = 0.0f;
    const float xo = (float)((double)x + offsetX_);
    if (rule_ == CR_add || rule_ == CR_multiply)
    {
        for (int i = 0; i < octaves_; ++i, mult *= frequency_, amp *= amplitude_)
            sum = (float)((double)noise1((float)((double)xo * mult)) * amp + sum);
        result = (float)(((double)sum * ooTotalAmplitude_ + 1.0) * 0.5);
    }
    else
    {
        for (int i = 0; i < octaves_; ++i, mult *= frequency_, amp *= amplitude_)
            sum = (float)(combine(rule_, noise1((float)((double)xo * mult))) * amp + sum);
        result = sum * ooTotalAmplitude_;
    }
    return applyBiasGain(result);
}

// ---- original evaluation order -------------------------------------------------------------------------------------------------------
// NoiseGenerator::getValue(x, y). The x87 evaluation order of the original (st = x87 register, X precision):
//   v0 = x + 4096 (register); floor via __ftol with the negative fix-up; rx0 = float(v0 - floor) is STORED to memory; rx1 = rx0 - 1
//   v1 = y + 4096; ry0 = v1 - floor (register, unrounded); ry1 = ry0 - 1
//   sx = ((3 - 2*rx0) * rx0) * rx0; sy likewise with ry0
//   t1 = ry0*g00.y + rx0*g00.x ; t2 = ry0*g10.y + rx1*g10.x ; A = t1 + sx*(t2 - t1)
//   t3 = ry1*g01.y + rx0*g01.x ; t4 = ry1*g11.y + rx1*g11.x ; B = t3 + sx*(t4 - t3) ; result = A + sy*(B - A)
// where gXY = g2[p[p[bx_X] + by_Y]] (bx1 = (bx0+1)&255 ...). The result is returned unrounded, in the x87 register.
template <class X> X MultiFractal::noise2Original(float x, float y) const
{
    const X v0 = static_cast<X>(x) + static_cast<X>(4096.0f);
    int ci = static_cast<int>(v0);                                  // __ftol: truncation
    if (v0 < static_cast<X>(0.0f) && v0 != static_cast<X>(ci)) --ci;
    const int bx0 = ci & 0xff, bx1 = (bx0 + 1) & 0xff;
    const float rx0f = static_cast<float>(v0 - static_cast<X>(ci)); // stored
    const X rx0 = rx0f;
    const X rx1 = rx0 - static_cast<X>(1.0f);

    const X v1 = static_cast<X>(y) + static_cast<X>(4096.0f);
    int cj = static_cast<int>(v1);
    if (v1 < static_cast<X>(0.0f) && v1 != static_cast<X>(cj)) --cj;
    const int by0 = cj & 0xff, by1 = (by0 + 1) & 0xff;
    const X ry0 = v1 - static_cast<X>(cj);
    const X ry1 = ry0 - static_cast<X>(1.0f);

    const X three = static_cast<X>(3.0f);
    const X sx = (three - (rx0 + rx0)) * rx0 * rx0;
    const X sy = (three - (ry0 + ry0)) * ry0 * ry0;

    const int a = p_[bx0], b = p_[bx1];
    const float *g00 = g2_[p_[a + by0]], *g01 = g2_[p_[a + by1]], *g10 = g2_[p_[b + by0]], *g11 = g2_[p_[b + by1]];
    const X t1 = ry0 * static_cast<X>(g00[1]) + rx0 * static_cast<X>(g00[0]);
    const X t2 = ry0 * static_cast<X>(g10[1]) + rx1 * static_cast<X>(g10[0]);
    const X A = t1 + sx * (t2 - t1);
    const X t3 = ry1 * static_cast<X>(g01[1]) + rx0 * static_cast<X>(g01[0]);
    const X t4 = ry1 * static_cast<X>(g11[1]) + rx1 * static_cast<X>(g11[0]);
    const X B = t3 + sx * (t4 - t3);
    return A + sy * (B - A);
}

// g1[i] = (float)(random % 512 - 256) / 256, g2[i][j] likewise, then g2[i] *= (1.0 / sqrt(x*x + y*y)) with the reciprocal kept in the register
// p shuffled with random % 256 for i = 255 .. 1; the three tables are then doubled (+0x102 entries).
template <class X> void MultiFractal::setSeedOriginal(uint32_t seed)
{
    seed_ = seed;
    RandomGenerator rnd(seed);
    int i, j, k;
    for (i = 0; i < B; i++)
    {
        p_[i] = i;
        g1_[i] = static_cast<float>(static_cast<int>(rnd.random() % (B + B)) - B) * 0.00390625f;
        for (j = 0; j < 2; j++)
            g2_[i][j] = static_cast<float>(static_cast<int>(rnd.random() % (B + B)) - B) * 0.00390625f;
        const X gx = g2_[i][0], gy = g2_[i][1];
        const X inv = static_cast<X>(1.0f) / static_cast<X>(std::sqrt(gy * gy + gx * gx));
        g2_[i][0] = static_cast<float>(inv * gx);
        g2_[i][1] = static_cast<float>(inv * gy);
    }
    while (--i)
    {
        k = p_[i];
        j = rnd.random() % B;
        p_[i] = p_[j];
        p_[j] = k;
    }
    for (i = 0; i < B + 2; i++)
    {
        p_[B + i] = p_[i];
        g1_[B + i] = g1_[i];
        for (j = 0; j < 2; j++) g2_[B + i][j] = g2_[i][j];
    }
}

// u = rx0 * g1[p[bx0]]; w = (rx0 - 1) * g1[p[bx1]]; result = u + ((3 - 2 rx0) * rx0 * rx0) * (w - u); rx0 = (x + 4096) - floor stays in the register
template <class X> X MultiFractal::noise1Original(float x) const
{
    const X v0 = static_cast<X>(x) + static_cast<X>(4096.0f);
    int ci = static_cast<int>(v0);
    if (v0 < static_cast<X>(0.0f) && v0 != static_cast<X>(ci)) --ci;
    const X rx0 = v0 - static_cast<X>(ci);
    const int bx0 = ci & 0xff, bx1 = (bx0 + 1) & 0xff;
    const X u = rx0 * static_cast<X>(g1_[p_[bx0]]);
    const X w = (rx0 - static_cast<X>(1.0f)) * static_cast<X>(g1_[p_[bx1]]);
    const X sx = (static_cast<X>(3.0f) - (rx0 + rx0)) * rx0 * rx0;
    return u + sx * (w - u);
}

template <class X> X MultiFractal::value1Original(float xin) const
{
    const X one = static_cast<X>(1.0f);
    const float x0 = static_cast<float>(static_cast<X>(xin) * static_cast<X>(scaleX_) + static_cast<X>(offsetX_));
    float oo;
    {
        X total = static_cast<X>(0.0f), pw = one;
        for (int i = 0; i < ooOctaves_; ++i)
        {
            total = total + pw;
            pw = pw * static_cast<X>(amplitude_);
        }
        oo = static_cast<float>(one / static_cast<X>(static_cast<float>(total)));
    }
    float freq = 1.0f, amp = 1.0f, sum = 0.0f;
    for (int i = 0; i < octaves_; ++i)
    {
        const X n = noise1Original<X>(static_cast<float>(static_cast<X>(freq) * static_cast<X>(x0)));
        sum = static_cast<float>(n * static_cast<X>(amp) + static_cast<X>(sum));
        freq = static_cast<float>(static_cast<X>(freq) * static_cast<X>(frequency_));
        amp = static_cast<float>(static_cast<X>(amp) * static_cast<X>(amplitude_));
    }
    if (useSin_)
        sum = x87::fsinFloat(static_cast<double>(static_cast<X>(sum) + static_cast<X>(x0)));
    float vf = static_cast<float>((static_cast<X>(sum) * static_cast<X>(oo) + one) * static_cast<X>(0.5f));
    if (useBias_)
    {
        const X e = static_cast<X>(x87::lnRatio(static_cast<double>(bias_), 0.5));
        float f = 0.0f;
        x87::powWithFloat(static_cast<double>(vf), static_cast<double>(e), &f);
        vf = f;
    }
    if (!useGain_) return static_cast<X>(vf);
    if (static_cast<X>(vf) < static_cast<X>(0.001)) return static_cast<X>(0.0f);
    if (!(static_cast<X>(vf) <= static_cast<X>(0.999))) return one;
    const float lnHalfF = static_cast<float>(x87::ln(0.5));
    const float pw = x87::lnOverFloat(static_cast<double>(one - static_cast<X>(gain_)), lnHalfF);
    float rf = 0.0f;
    if (vf < 0.5f)
        return static_cast<X>(x87::powWithFloat(static_cast<double>(static_cast<X>(vf) + static_cast<X>(vf)), static_cast<double>(pw), &rf)) * static_cast<X>(0.5f);
    const X base = (one - static_cast<X>(vf)) + (one - static_cast<X>(vf));
    return one - static_cast<X>(x87::powWithFloat(static_cast<double>(base), static_cast<double>(pw), &rf)) * static_cast<X>(0.5f);
}

// MultiFractal::getValueCache without the cache lookup (the caller keeps the per-pole cache). Field offsets: +4 scaleX, +8 scaleY
// +0xc offsetX, +0x10 offsetY, +0x14 octaves, +0x18 frequency, +0x1c amplitude, +0x20 1/sum, +0x24 useBias, +0x28 bias, +0x2c useGain, +0x30 gain,
// +0x34 useSin, +0x38 rule. Constants: 4096, ln(0.5) as float (static, set by the initialiser).
template <class X> X MultiFractal::valueOriginal(float xin, float zin, float *stored) const
{
    const X one = static_cast<X>(1.0f);
    const float x1 = static_cast<float>(static_cast<X>(xin) * static_cast<X>(scaleX_));
    const float y1 = static_cast<float>(static_cast<X>(zin) * static_cast<X>(scaleY_));
    const float yo = static_cast<float>(static_cast<X>(y1) + static_cast<X>(offsetY_));
    const float xo = static_cast<float>(static_cast<X>(x1) + static_cast<X>(offsetX_));
    float freq = 1.0f, amp = 1.0f, sum = 0.0f;
    X v = static_cast<X>(0.0f);
    // +0x20: total = sum of amplitude^i with total and the running power kept in registers; stored as float; then 1.0 / total stored as float
    float oo;
    {
        X total = static_cast<X>(0.0f), pw = static_cast<X>(1.0f);
        for (int i = 0; i < ooOctaves_; ++i)
        {
            total = total + pw;
            pw = pw * static_cast<X>(amplitude_);
        }
        oo = static_cast<float>(static_cast<X>(1.0f) / static_cast<X>(static_cast<float>(total)));
    }
    if (rule_ >= CR_COUNT)
    {   // default of the switch: falls to the bias/gain stage with an empty register (not produced by valid data)
        *stored = 0.0f;
        return static_cast<X>(0.0f);
    }
    for (int i = 0; i < octaves_; ++i)
    {
        const X n = noise2Original<X>(static_cast<float>(static_cast<X>(xo) * static_cast<X>(freq)),
                                      static_cast<float>(static_cast<X>(yo) * static_cast<X>(freq)));
        X term;
        switch (rule_)
        {
        case CR_add:
        case CR_multiply: term = n * static_cast<X>(amp); break;
        case CR_crest: term = (one - (n < static_cast<X>(0.0f) ? -n : n)) * static_cast<X>(amp); break;
        case CR_turbulence: term = (n < static_cast<X>(0.0f) ? -n : n) * static_cast<X>(amp); break;
        case CR_crestClamp:
        {
            X c = n;
            if (c < static_cast<X>(0.0f)) c = static_cast<X>(0.0f);
            else if (c > one) c = one;
            term = (one - c) * static_cast<X>(amp);
            break;
        }
        default:
        {
            X c = n;
            if (c < static_cast<X>(0.0f)) c = static_cast<X>(0.0f);
            else if (c > one) c = one;
            term = c * static_cast<X>(amp);
            break;
        }
        }
        sum = static_cast<float>(term + static_cast<X>(sum));
        freq = static_cast<float>(static_cast<X>(freq) * static_cast<X>(frequency_));
        amp = static_cast<float>(static_cast<X>(amp) * static_cast<X>(amplitude_));
    }
    if (useSin_)
        sum = x87::fsinFloat(static_cast<double>(static_cast<X>(sum) + static_cast<X>(x1)));
    if (rule_ == CR_add || rule_ == CR_multiply)
        v = (static_cast<X>(sum) * static_cast<X>(oo) + one) * static_cast<X>(0.5f);
    else
        v = static_cast<X>(sum) * static_cast<X>(oo);

    float vf = static_cast<float>(v);                       // the original stores the value as a float here
    if (useBias_)
    {
        const X e = static_cast<X>(x87::lnRatio(static_cast<double>(bias_), 0.5));
        v = static_cast<X>(x87::powWithFloat(static_cast<double>(vf), static_cast<double>(e), &vf));
    }
    if (useGain_)
    {
        if (v < static_cast<X>(0.001))
        {
            *stored = 0.0f;
            return static_cast<X>(0.0f);
        }
        if (v > static_cast<X>(0.999))
        {
            *stored = 1.0f;
            return one;
        }
        const float lnHalfF = static_cast<float>(x87::ln(0.5));
        const float pw = x87::lnOverFloat(static_cast<double>(one - static_cast<X>(gain_)), lnHalfF);
        float rf = 0.0f;
        if (v < static_cast<X>(0.5f))
        {
            const X r = static_cast<X>(x87::powWithFloat(static_cast<double>(static_cast<X>(vf) + static_cast<X>(vf)), static_cast<double>(pw), &rf)) * static_cast<X>(0.5f);
            *stored = static_cast<float>(r);
            return r;
        }
        const X base = (one - static_cast<X>(vf)) + (one - static_cast<X>(vf));
        const X r = one - static_cast<X>(x87::powWithFloat(static_cast<double>(base), static_cast<double>(pw), &rf)) * static_cast<X>(0.5f);
        *stored = static_cast<float>(r);
        return r;
    }
    *stored = static_cast<float>(v);
    return v;
}

template void MultiFractal::setSeedOriginal<double>(uint32_t);
template void MultiFractal::setSeedOriginal<float>(uint32_t);
template double MultiFractal::noise1Original<double>(float) const;
template float MultiFractal::noise1Original<float>(float) const;
template double MultiFractal::value1Original<double>(float) const;
template float MultiFractal::value1Original<float>(float) const;
template double MultiFractal::noise2Original<double>(float, float) const;
template float MultiFractal::noise2Original<float>(float, float) const;
template double MultiFractal::valueOriginal<double>(float, float, float *) const;
template float MultiFractal::valueOriginal<float>(float, float, float *) const;

}} // namespace swg::terrain

namespace swg { namespace terrain {

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the original object's fields: +0 seed, +4 scaleX, +8 scaleY, +0xc offsetX, +0x10 offsetY, +0x14 octaves, +0x18 frequency
// +0x1c amplitude, +0x24 useBias, +0x28 bias, +0x2c useGain, +0x30 gain, +0x34 useSin, +0x38 combination rule.  `this` is the left operand, `other`
// the argument: each float test loads A = this value and B = other value, then (A - 1e-5) <= B (fcompp; a NaN fails) and B <= (A + 1e-5), both bounds
// formed in the x87 register precision.
namespace
{
    bool within(const X87::Rounder &q, float a, float b)
    {
        const double kEpsilon = 9.99999975e-06;
        const X87::Ext low = q.e(a) - kEpsilon;
        if (b < low.v || b != b)
            return false;
        const X87::Ext high = kEpsilon + q.e(a);
        return b <= high.v;
    }
}

bool MultiFractal::operator==(const MultiFractal &other) const
{
    if (seed_ != other.seed_)
        return false;
    const X87::Rounder q;
    if (!within(q, scaleX_, other.scaleX_) || !within(q, scaleY_, other.scaleY_) || !within(q, offsetX_, other.offsetX_) || !within(q, offsetY_, other.offsetY_))
        return false;
    if (octaves_ != other.octaves_)
        return false;
    if (octaves_ != 1 && (!within(q, frequency_, other.frequency_) || !within(q, amplitude_, other.amplitude_)))
        return false;
    if (useBias_ != other.useBias_)
        return false;
    if (useBias_ && !within(q, bias_, other.bias_))
        return false;
    if (useGain_ != other.useGain_)
        return false;
    if (useGain_ && !within(q, gain_, other.gain_))
        return false;
    if (rule_ != other.rule_)
        return false;
    return useSin_ == other.useSin_;
}

}} // namespace swg::terrain
