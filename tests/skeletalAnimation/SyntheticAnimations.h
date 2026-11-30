// SyntheticAnimations.h -- TEST-ONLY generators of synthetic .ans / .skt IFF files.
//
// The generators write the FILE FORMAT from structured specifications (the spec is the independent source of truth: the unit test checks the loaders
// against the spec).  The byte layouts written here follow the formats the original's loaders read (KFAT 0003, CKAT 0001, SKTM 0002 / 0001, SLOD 0000).
#ifndef SWG_TESTS_SYNTHETICANIMATIONS_H
#define SWG_TESTS_SYNTHETICANIMATIONS_H

#include "Crc.h"
#include "CrcString.h"
#include "Quaternion.h"
#include "Tag.h"
#include "Vector.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace Synth
{
    // ------------------------------------------------------------------------------------------------ rng
    struct Rng
    {
        uint64_t s;
        explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 1) {}
        uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return static_cast<uint32_t>(s >> 16); }
        float unit() { return static_cast<float>(next() & 0xffffff) / 16777216.0f; }
        float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
        int   irange(int lo, int hi) { return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo + 1)); }
        bool  coin() { return (next() & 1) != 0; }
    };

    // ------------------------------------------------------------------------------------------------ IFF writer
    class IffBuilder
    {
    public:
        void beginForm(const char *formType)           // FORM <size> <type>
        {
            put4("FORM"); starts_.push_back(b_.size()); put32be(0); put4(formType);
        }
        void endForm()
        {
            const size_t at = starts_.back(); starts_.pop_back();
            const uint32_t size = static_cast<uint32_t>(b_.size() - at - 4);
            b_[at] = uint8_t(size >> 24); b_[at + 1] = uint8_t(size >> 16); b_[at + 2] = uint8_t(size >> 8); b_[at + 3] = uint8_t(size);
        }
        void beginChunk(const char *tag) { put4(tag); starts_.push_back(b_.size()); put32be(0); }
        void endChunk() { const size_t at = starts_.back(); starts_.pop_back(); const uint32_t size = static_cast<uint32_t>(b_.size() - at - 4);
                          b_[at] = uint8_t(size >> 24); b_[at + 1] = uint8_t(size >> 16); b_[at + 2] = uint8_t(size >> 8); b_[at + 3] = uint8_t(size); }
        void u8(uint32_t v) { b_.push_back(uint8_t(v)); }
        void i16(int v) { b_.push_back(uint8_t(v)); b_.push_back(uint8_t(v >> 8)); }
        void i32(int32_t v) { for (int i = 0; i < 4; ++i) b_.push_back(uint8_t(uint32_t(v) >> (8 * i))); }
        void u32(uint32_t v) { i32(static_cast<int32_t>(v)); }
        void f32(float f) { uint32_t u; std::memcpy(&u, &f, 4); u32(u); }
        void str(const std::string &s) { for (size_t i = 0; i < s.size(); ++i) b_.push_back(uint8_t(s[i])); b_.push_back(0); }
        void quat(const Quaternion &q) { f32(q.w); f32(q.x); f32(q.y); f32(q.z); }
        void vec(const Vector &v) { f32(v.x); f32(v.y); f32(v.z); }
        const std::vector<uint8_t> &bytes() const { return b_; }
        std::vector<uint8_t> &mutableBytes() { return b_; }
    private:
        void put4(const char *t) { for (int i = 0; i < 4; ++i) b_.push_back(uint8_t(t[i])); }
        void put32be(uint32_t v) { b_.push_back(uint8_t(v >> 24)); b_.push_back(uint8_t(v >> 16)); b_.push_back(uint8_t(v >> 8)); b_.push_back(uint8_t(v)); }
        std::vector<uint8_t> b_;
        std::vector<size_t> starts_;
    };

    // ------------------------------------------------------------------------------------------------ messages
    struct MessageSpec { std::string name; std::vector<int> frames; };

    inline void writeMessages(IffBuilder &w, const std::vector<MessageSpec> &messages)
    {
        w.beginForm("MSGS");
        w.beginChunk("INFO"); w.i16(static_cast<int>(messages.size())); w.endChunk();
        for (size_t i = 0; i < messages.size(); ++i)
        {
            w.beginChunk("MESG");
            w.i16(static_cast<int>(messages[i].frames.size()));
            w.str(messages[i].name);
            for (size_t f = 0; f < messages[i].frames.size(); ++f) w.i16(messages[i].frames[f]);
            w.endChunk();
        }
        w.endForm();
    }

    // names sorted by CRC like the shipped files (getTransformIndex relies on it)
    inline bool crcLess(const std::string &a, const std::string &b)
    {
        return CrcString::normalizeAndCalculate(a.c_str()) < CrcString::normalizeAndCalculate(b.c_str());
    }

    inline Quaternion randomUnitQuaternion(Rng &r)
    {
        Quaternion q(r.range(-1, 1), r.range(-1, 1), r.range(-1, 1), r.range(-1, 1));
        const float m = std::sqrt(q.getMagnitudeSquared());
        if (!(m > 1e-3f)) return Quaternion::identity;
        q.w /= m; q.x /= m; q.y /= m; q.z /= m;
        return q;
    }

    // ------------------------------------------------------------------------------------------------ KFAT 0003
    struct KfatSpec
    {
        float fps = 30.0f;
        int   frameCount = 0;
        struct Xf { std::string name; bool animRot = false; int rotIdx = 0; unsigned mask = 0; int ch[3] = { 0, 0, 0 }; };
        std::vector<Xf> xf;
        std::vector<std::vector<std::pair<int, Quaternion> > > rotChannels;
        std::vector<Quaternion> staticRot;
        std::vector<std::vector<std::pair<int, float> > > transChannels;
        std::vector<float> staticTrans;
        std::vector<MessageSpec> messages;
        bool hasLocT = false; float averageSpeed = 0.0f; std::vector<std::pair<int, Vector> > locT;
        bool hasLocR = false; std::vector<std::pair<int, Quaternion> > locR;
    };

    // strictly ascending frame numbers 0 .. last (the first key at 0, the last key at frameCount)
    inline std::vector<int> randomFrames(Rng &r, int frameCount, int keys)
    {
        std::vector<int> f;
        f.push_back(0);
        for (int i = 1; i < keys - 1; ++i) f.push_back(r.irange(1, std::max(1, frameCount - 1)));
        f.push_back(std::max(1, frameCount));
        std::sort(f.begin(), f.end());
        f.erase(std::unique(f.begin(), f.end()), f.end());
        if (f.size() == 1) f.push_back(f[0] + 1);
        return f;
    }

    inline KfatSpec randomKfat(Rng &r, int maxTransforms = 6)
    {
        KfatSpec s;
        s.fps = r.coin() ? 30.0f : r.range(5.0f, 60.0f);
        s.frameCount = r.irange(1, 90);
        const int n = r.irange(1, maxTransforms);
        std::vector<std::string> names;
        for (int i = 0; i < n; ++i) names.push_back("joint" + std::to_string(r.next() % 100000));
        std::sort(names.begin(), names.end(), crcLess);
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (size_t i = 0; i < names.size(); ++i)
        {
            KfatSpec::Xf x;
            x.name = names[i];
            x.animRot = r.coin();
            if (x.animRot)
            {
                x.rotIdx = static_cast<int>(s.rotChannels.size());
                std::vector<std::pair<int, Quaternion> > keys;
                const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 9));
                for (size_t k = 0; k < fr.size(); ++k) keys.push_back(std::make_pair(fr[k], randomUnitQuaternion(r)));
                s.rotChannels.push_back(keys);
            }
            else
            {
                x.rotIdx = static_cast<int>(s.staticRot.size());
                s.staticRot.push_back(randomUnitQuaternion(r));
            }
            x.mask = (static_cast<unsigned>(r.next()) & 7u) << 3;     // x = 0x08, y = 0x10, z = 0x20
            for (int c = 0; c < 3; ++c)
            {
                if (x.mask & (8u << c))
                {
                    x.ch[c] = static_cast<int>(s.transChannels.size());
                    std::vector<std::pair<int, float> > keys;
                    const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 9));
                    for (size_t k = 0; k < fr.size(); ++k) keys.push_back(std::make_pair(fr[k], r.range(-5.0f, 5.0f)));
                    s.transChannels.push_back(keys);
                }
                else
                {
                    x.ch[c] = static_cast<int>(s.staticTrans.size());
                    s.staticTrans.push_back(r.range(-5.0f, 5.0f));
                }
            }
            s.xf.push_back(x);
        }
        if (r.coin())
        {
            MessageSpec m; m.name = "msg" + std::to_string(r.next() % 50);
            const int c = r.irange(1, 6);
            for (int i = 0; i < c; ++i) m.frames.push_back(r.irange(0, s.frameCount));
            std::sort(m.frames.begin(), m.frames.end());
            s.messages.push_back(m);
        }
        s.hasLocT = r.irange(0, 2) == 0;
        if (s.hasLocT)
        {
            s.averageSpeed = r.range(0.1f, 5.0f);
            const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 7));
            for (size_t k = 0; k < fr.size(); ++k) s.locT.push_back(std::make_pair(fr[k], Vector(r.range(-3, 3), r.range(-3, 3), r.range(-3, 3))));
        }
        s.hasLocR = r.irange(0, 2) == 0;
        if (s.hasLocR)
        {
            const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 7));
            for (size_t k = 0; k < fr.size(); ++k) s.locR.push_back(std::make_pair(fr[k], randomUnitQuaternion(r)));
        }
        return s;
    }

    inline std::vector<uint8_t> buildKfat0003(const KfatSpec &s)
    {
        IffBuilder w;
        w.beginForm("KFAT"); w.beginForm("0003");
        w.beginChunk("INFO");
        w.f32(s.fps); w.i32(s.frameCount); w.i32(static_cast<int>(s.xf.size()));
        w.i32(static_cast<int>(s.rotChannels.size())); w.i32(static_cast<int>(s.staticRot.size()));
        w.i32(static_cast<int>(s.transChannels.size())); w.i32(static_cast<int>(s.staticTrans.size()));
        w.endChunk();
        w.beginForm("XFRM");
        for (size_t i = 0; i < s.xf.size(); ++i)
        {
            const KfatSpec::Xf &x = s.xf[i];
            w.beginChunk("XFIN");
            w.str(x.name); w.u8(x.animRot ? 1 : 0); w.i32(x.rotIdx); w.u32(x.mask); w.i32(x.ch[0]); w.i32(x.ch[1]); w.i32(x.ch[2]);
            w.endChunk();
        }
        w.endForm();
        if (!s.rotChannels.empty())
        {
            w.beginForm("AROT");
            for (size_t c = 0; c < s.rotChannels.size(); ++c)
            {
                w.beginChunk("QCHN"); w.i32(static_cast<int>(s.rotChannels[c].size()));
                for (size_t k = 0; k < s.rotChannels[c].size(); ++k) { w.i32(s.rotChannels[c][k].first); w.quat(s.rotChannels[c][k].second); }
                w.endChunk();
            }
            w.endForm();
        }
        if (!s.staticRot.empty())
        {
            w.beginChunk("SROT");
            for (size_t i = 0; i < s.staticRot.size(); ++i) w.quat(s.staticRot[i]);
            w.endChunk();
        }
        if (!s.transChannels.empty())
        {
            w.beginForm("ATRN");
            for (size_t c = 0; c < s.transChannels.size(); ++c)
            {
                w.beginChunk("CHNL"); w.i32(static_cast<int>(s.transChannels[c].size()));
                for (size_t k = 0; k < s.transChannels[c].size(); ++k) { w.i32(s.transChannels[c][k].first); w.f32(s.transChannels[c][k].second); }
                w.endChunk();
            }
            w.endForm();
        }
        if (!s.staticTrans.empty())
        {
            w.beginChunk("STRN");
            for (size_t i = 0; i < s.staticTrans.size(); ++i) w.f32(s.staticTrans[i]);
            w.endChunk();
        }
        if (!s.messages.empty()) writeMessages(w, s.messages);
        if (s.hasLocT)
        {
            w.beginChunk("LOCT"); w.f32(s.averageSpeed); w.i16(static_cast<int>(s.locT.size()));
            for (size_t k = 0; k < s.locT.size(); ++k) { w.i16(s.locT[k].first); w.vec(s.locT[k].second); }
            w.endChunk();
        }
        if (s.hasLocR)
        {
            w.beginChunk("LOCR"); w.i16(static_cast<int>(s.locR.size()));
            for (size_t k = 0; k < s.locR.size(); ++k) { w.i16(s.locR[k].first); w.quat(s.locR[k].second); }
            w.endChunk();
        }
        w.endForm(); w.endForm();
        return w.bytes();
    }

    // ------------------------------------------------------------------------------------------------ CKAT 0001
    struct CkatSpec
    {
        float fps = 30.0f;
        int   frameCount = 0;
        struct Xf { std::string name; bool animRot = false; int rotIdx = 0; unsigned mask = 0; int ch[3] = { 0, 0, 0 }; };
        std::vector<Xf> xf;
        struct RotChannel { uint8_t fmt[3]; std::vector<std::pair<int, uint32_t> > keys; };
        std::vector<RotChannel> rotChannels;
        struct StaticRot { uint8_t fmt[3]; uint32_t packed; };
        std::vector<StaticRot> staticRot;
        std::vector<std::vector<std::pair<int, float> > > transChannels;
        std::vector<float> staticTrans;
        std::vector<MessageSpec> messages;
        bool hasLocT = false; float averageSpeed = 0.0f; std::vector<std::pair<int, Vector> > locT;
        bool hasLocR = false; RotChannel locR;
    };

    // packed rotation values that expand to finite quaternions for the given formats: pack a random unit quaternion with the library compressor would
    // need the library; instead use small random component codes (x,y: 11 bit magnitude+sign, z: 10 bit) which keep x^2+y^2+z^2 <= 1 for the formats used
    inline uint32_t randomPacked(Rng &r)
    {
        const uint32_t x = (r.next() & 0x3ff) % 360 | ((r.next() & 1) ? 0x400u : 0u);      // magnitude small, sign random
        const uint32_t y = (r.next() & 0x3ff) % 360 | ((r.next() & 1) ? 0x400u : 0u);
        const uint32_t z = (r.next() & 0x1ff) % 200 | ((r.next() & 1) ? 0x200u : 0u);
        return (x << 21) | (y << 10) | z;
    }

    inline CkatSpec::RotChannel randomCkatRotChannel(Rng &r, int frameCount, int keys)
    {
        CkatSpec::RotChannel c;
        // formats seen in the shipped data: 0x86/0xa2/0xa0 class; any combination is legal for the code, these keep the values small
        static const uint8_t fx[] = { 0x86, 0x85, 0x84, 0x87 };
        static const uint8_t fy[] = { 0xa0, 0x9f, 0xa2, 0x9d };
        static const uint8_t fz[] = { 0xa0, 0x9f, 0xa2, 0x9e };
        c.fmt[0] = fx[r.next() % 4]; c.fmt[1] = fy[r.next() % 4]; c.fmt[2] = fz[r.next() % 4];
        const std::vector<int> fr = randomFrames(r, frameCount, keys);
        for (size_t k = 0; k < fr.size(); ++k) c.keys.push_back(std::make_pair(fr[k], randomPacked(r)));
        return c;
    }

    inline CkatSpec randomCkat(Rng &r, int maxTransforms = 6)
    {
        CkatSpec s;
        s.fps = r.coin() ? 30.0f : r.range(5.0f, 60.0f);
        s.frameCount = r.irange(1, 120);
        const int n = r.irange(1, maxTransforms);
        std::vector<std::string> names;
        for (int i = 0; i < n; ++i) names.push_back("joint" + std::to_string(r.next() % 100000));
        std::sort(names.begin(), names.end(), crcLess);
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (size_t i = 0; i < names.size(); ++i)
        {
            CkatSpec::Xf x;
            x.name = names[i];
            x.animRot = r.coin();
            if (x.animRot)
            {
                x.rotIdx = static_cast<int>(s.rotChannels.size());
                s.rotChannels.push_back(randomCkatRotChannel(r, s.frameCount, r.irange(2, 9)));
            }
            else
            {
                x.rotIdx = static_cast<int>(s.staticRot.size());
                CkatSpec::StaticRot sr;
                const CkatSpec::RotChannel f = randomCkatRotChannel(r, 4, 2);
                sr.fmt[0] = f.fmt[0]; sr.fmt[1] = f.fmt[1]; sr.fmt[2] = f.fmt[2]; sr.packed = randomPacked(r);
                s.staticRot.push_back(sr);
            }
            x.mask = (static_cast<unsigned>(r.next()) & 7u) << 3;
            for (int c = 0; c < 3; ++c)
            {
                if (x.mask & (8u << c))
                {
                    x.ch[c] = static_cast<int>(s.transChannels.size());
                    std::vector<std::pair<int, float> > keys;
                    const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 9));
                    for (size_t k = 0; k < fr.size(); ++k) keys.push_back(std::make_pair(fr[k], r.range(-5.0f, 5.0f)));
                    s.transChannels.push_back(keys);
                }
                else
                {
                    x.ch[c] = static_cast<int>(s.staticTrans.size());
                    s.staticTrans.push_back(r.range(-5.0f, 5.0f));
                }
            }
            s.xf.push_back(x);
        }
        if (r.coin())
        {
            MessageSpec m; m.name = "msg" + std::to_string(r.next() % 50);
            const int c = r.irange(1, 6);
            for (int i = 0; i < c; ++i) m.frames.push_back(r.irange(0, s.frameCount));
            std::sort(m.frames.begin(), m.frames.end());
            s.messages.push_back(m);
        }
        s.hasLocT = r.irange(0, 2) == 0;
        if (s.hasLocT)
        {
            s.averageSpeed = r.range(0.1f, 5.0f);
            const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 7));
            for (size_t k = 0; k < fr.size(); ++k) s.locT.push_back(std::make_pair(fr[k], Vector(r.range(-3, 3), r.range(-3, 3), r.range(-3, 3))));
        }
        s.hasLocR = r.irange(0, 2) == 0;
        if (s.hasLocR)
            s.locR = randomCkatRotChannel(r, s.frameCount, r.irange(2, 7));
        return s;
    }

    inline void writeCkatRotChannel(IffBuilder &w, const CkatSpec::RotChannel &c)
    {
        w.beginChunk("QCHN"); w.i16(static_cast<int>(c.keys.size())); w.u8(c.fmt[0]); w.u8(c.fmt[1]); w.u8(c.fmt[2]);
        for (size_t k = 0; k < c.keys.size(); ++k) { w.i16(c.keys[k].first); w.u32(c.keys[k].second); }
        w.endChunk();
    }

    inline std::vector<uint8_t> buildCkat0001(const CkatSpec &s)
    {
        IffBuilder w;
        w.beginForm("CKAT"); w.beginForm("0001");
        w.beginChunk("INFO");
        w.f32(s.fps); w.i16(s.frameCount); w.i16(static_cast<int>(s.xf.size()));
        w.i16(static_cast<int>(s.rotChannels.size())); w.i16(static_cast<int>(s.staticRot.size()));
        w.i16(static_cast<int>(s.transChannels.size())); w.i16(static_cast<int>(s.staticTrans.size()));
        w.endChunk();
        w.beginForm("XFRM");
        for (size_t i = 0; i < s.xf.size(); ++i)
        {
            const CkatSpec::Xf &x = s.xf[i];
            w.beginChunk("XFIN");
            w.str(x.name); w.u8(x.animRot ? 1 : 0); w.i16(x.rotIdx); w.u8(x.mask); w.i16(x.ch[0]); w.i16(x.ch[1]); w.i16(x.ch[2]);
            w.endChunk();
        }
        w.endForm();
        if (!s.rotChannels.empty())
        {
            w.beginForm("AROT");
            for (size_t c = 0; c < s.rotChannels.size(); ++c) writeCkatRotChannel(w, s.rotChannels[c]);
            w.endForm();
        }
        if (!s.staticRot.empty())
        {
            w.beginChunk("SROT");
            for (size_t i = 0; i < s.staticRot.size(); ++i) { w.u8(s.staticRot[i].fmt[0]); w.u8(s.staticRot[i].fmt[1]); w.u8(s.staticRot[i].fmt[2]); w.u32(s.staticRot[i].packed); }
            w.endChunk();
        }
        if (!s.transChannels.empty())
        {
            w.beginForm("ATRN");
            for (size_t c = 0; c < s.transChannels.size(); ++c)
            {
                w.beginChunk("CHNL"); w.i16(static_cast<int>(s.transChannels[c].size()));
                for (size_t k = 0; k < s.transChannels[c].size(); ++k) { w.i16(s.transChannels[c][k].first); w.f32(s.transChannels[c][k].second); }
                w.endChunk();
            }
            w.endForm();
        }
        if (!s.staticTrans.empty())
        {
            w.beginChunk("STRN");
            for (size_t i = 0; i < s.staticTrans.size(); ++i) w.f32(s.staticTrans[i]);
            w.endChunk();
        }
        if (!s.messages.empty()) writeMessages(w, s.messages);
        if (s.hasLocT)
        {
            w.beginChunk("LOCT"); w.f32(s.averageSpeed); w.i16(static_cast<int>(s.locT.size()));
            for (size_t k = 0; k < s.locT.size(); ++k) { w.i16(s.locT[k].first); w.vec(s.locT[k].second); }
            w.endChunk();
        }
        if (s.hasLocR) writeCkatRotChannel(w, s.locR);
        w.endForm(); w.endForm();
        return w.bytes();
    }

    // ------------------------------------------------------------------------------------------------ SKTM / SLOD
    struct SktSpec
    {
        std::vector<std::string> names;
        std::vector<int> parents;
        std::vector<Quaternion> pre, post, bindRot;
        std::vector<Vector> bindTrans;
        std::vector<uint32_t> order;
    };

    inline SktSpec randomSkt(Rng &r, int joints)
    {
        SktSpec s;
        for (int i = 0; i < joints; ++i)
        {
            s.names.push_back("bone" + std::to_string(i) + "_" + std::to_string(r.next() % 1000));
            s.parents.push_back(i == 0 ? -1 : (r.irange(0, 5) == 0 ? -1 : r.irange(0, i - 1)));
            s.pre.push_back(randomUnitQuaternion(r)); s.post.push_back(randomUnitQuaternion(r)); s.bindRot.push_back(randomUnitQuaternion(r));
            s.bindTrans.push_back(Vector(r.range(-2, 2), r.range(-2, 2), r.range(-2, 2)));
            s.order.push_back(r.next() % 6);
        }
        return s;
    }

    // version 1 carries the BPMJ chunk (12 floats per joint, ignored by the loader), version 2 does not
    inline std::vector<uint8_t> buildSktm(const SktSpec &s, int version)
    {
        IffBuilder w;
        w.beginForm("SKTM"); w.beginForm(version == 1 ? "0001" : "0002");
        w.beginChunk("INFO"); w.i32(static_cast<int>(s.names.size())); w.endChunk();
        w.beginChunk("NAME"); for (size_t i = 0; i < s.names.size(); ++i) w.str(s.names[i]); w.endChunk();
        w.beginChunk("PRNT"); for (size_t i = 0; i < s.parents.size(); ++i) w.i32(s.parents[i]); w.endChunk();
        w.beginChunk("RPRE"); for (size_t i = 0; i < s.pre.size(); ++i) w.quat(s.pre[i]); w.endChunk();
        w.beginChunk("RPST"); for (size_t i = 0; i < s.post.size(); ++i) w.quat(s.post[i]); w.endChunk();
        w.beginChunk("BPTR"); for (size_t i = 0; i < s.bindTrans.size(); ++i) w.vec(s.bindTrans[i]); w.endChunk();
        w.beginChunk("BPRO"); for (size_t i = 0; i < s.bindRot.size(); ++i) w.quat(s.bindRot[i]); w.endChunk();
        if (version == 1)
        {
            w.beginChunk("BPMJ");
            for (size_t i = 0; i < s.names.size(); ++i) for (int k = 0; k < 12; ++k) w.f32(k % 5 == 0 ? 1.0f : 0.0f);
            w.endChunk();
        }
        w.beginChunk("JROR"); for (size_t i = 0; i < s.order.size(); ++i) w.u32(s.order[i]); w.endChunk();
        w.endForm(); w.endForm();
        return w.bytes();
    }

    // ------------------------------------------------------------------------------------------------ KFAT 0002 (Euler angle channels)
    struct Kfat2Spec
    {
        float fps = 30.0f;
        int   frameCount = 0;
        struct Xf { std::string name; unsigned rotationMask = 0; int rot[3] = { 0, 0, 0 }; unsigned mask = 0; int ch[3] = { 0, 0, 0 }; };
        std::vector<Xf> xf;
        std::vector<std::vector<std::pair<int, float> > > eulerChannels;     // animated Euler angle channels (AROT)
        std::vector<float> staticEuler;                                     // static Euler angles (SROT)
        std::vector<std::vector<std::pair<int, float> > > transChannels;
        std::vector<float> staticTrans;
        std::vector<MessageSpec> messages;
    };

    inline Kfat2Spec randomKfat2(Rng &r, int maxTransforms = 5)
    {
        Kfat2Spec s;
        s.fps = r.range(10.0f, 40.0f);
        s.frameCount = r.irange(2, 40);
        const int n = r.irange(1, maxTransforms);
        std::vector<std::string> names;
        for (int i = 0; i < n; ++i) names.push_back("joint" + std::to_string(r.next() % 100000));
        std::sort(names.begin(), names.end(), crcLess);
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (size_t i = 0; i < names.size(); ++i)
        {
            Kfat2Spec::Xf x;
            x.name = names[i];
            x.rotationMask = static_cast<unsigned>(r.next()) & 7u;
            for (int c = 0; c < 3; ++c)
            {
                if (x.rotationMask & (1u << c))
                {
                    x.rot[c] = static_cast<int>(s.eulerChannels.size());
                    std::vector<std::pair<int, float> > keys;
                    const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 7));
                    for (size_t k = 0; k < fr.size(); ++k) keys.push_back(std::make_pair(fr[k], r.range(-3.0f, 3.0f)));
                    s.eulerChannels.push_back(keys);
                }
                else
                {
                    x.rot[c] = static_cast<int>(s.staticEuler.size());
                    s.staticEuler.push_back(r.range(-3.0f, 3.0f));
                }
            }
            x.mask = (static_cast<unsigned>(r.next()) & 7u) << 3;
            for (int c = 0; c < 3; ++c)
            {
                if (x.mask & (8u << c))
                {
                    x.ch[c] = static_cast<int>(s.transChannels.size());
                    std::vector<std::pair<int, float> > keys;
                    const std::vector<int> fr = randomFrames(r, s.frameCount, r.irange(2, 6));
                    for (size_t k = 0; k < fr.size(); ++k) keys.push_back(std::make_pair(fr[k], r.range(-5.0f, 5.0f)));
                    s.transChannels.push_back(keys);
                }
                else
                {
                    x.ch[c] = static_cast<int>(s.staticTrans.size());
                    s.staticTrans.push_back(r.range(-5.0f, 5.0f));
                }
            }
            s.xf.push_back(x);
        }
        return s;
    }

    inline std::vector<uint8_t> buildKfat0002(const Kfat2Spec &s)
    {
        IffBuilder w;
        w.beginForm("KFAT"); w.beginForm("0002");
        w.beginChunk("INFO");
        w.f32(s.fps); w.i32(s.frameCount); w.i32(static_cast<int>(s.xf.size()));
        w.i32(static_cast<int>(s.eulerChannels.size())); w.i32(static_cast<int>(s.staticEuler.size()));
        w.i32(static_cast<int>(s.transChannels.size())); w.i32(static_cast<int>(s.staticTrans.size()));
        w.endChunk();
        w.beginForm("XFRM");
        for (size_t i = 0; i < s.xf.size(); ++i)
        {
            const Kfat2Spec::Xf &x = s.xf[i];
            w.beginChunk("XFIN");
            w.str(x.name); w.u32(x.rotationMask); w.i32(x.rot[0]); w.i32(x.rot[1]); w.i32(x.rot[2]);
            w.u32(x.mask); w.i32(x.ch[0]); w.i32(x.ch[1]); w.i32(x.ch[2]);
            w.endChunk();
        }
        w.endForm();
        if (!s.eulerChannels.empty())
        {
            w.beginForm("AROT");
            for (size_t c = 0; c < s.eulerChannels.size(); ++c)
            {
                w.beginChunk("CHNL"); w.i32(static_cast<int>(s.eulerChannels[c].size()));
                for (size_t k = 0; k < s.eulerChannels[c].size(); ++k) { w.i32(s.eulerChannels[c][k].first); w.f32(s.eulerChannels[c][k].second); }
                w.endChunk();
            }
            w.endForm();
        }
        if (!s.staticEuler.empty())
        {
            w.beginChunk("SROT");
            for (size_t i = 0; i < s.staticEuler.size(); ++i) w.f32(s.staticEuler[i]);
            w.endChunk();
        }
        if (!s.transChannels.empty())
        {
            w.beginForm("ATRN");
            for (size_t c = 0; c < s.transChannels.size(); ++c)
            {
                w.beginChunk("CHNL"); w.i32(static_cast<int>(s.transChannels[c].size()));
                for (size_t k = 0; k < s.transChannels[c].size(); ++k) { w.i32(s.transChannels[c][k].first); w.f32(s.transChannels[c][k].second); }
                w.endChunk();
            }
            w.endForm();
        }
        if (!s.staticTrans.empty())
        {
            w.beginChunk("STRN");
            for (size_t i = 0; i < s.staticTrans.size(); ++i) w.f32(s.staticTrans[i]);
            w.endChunk();
        }
        if (!s.messages.empty()) writeMessages(w, s.messages);
        w.endForm(); w.endForm();
        return w.bytes();
    }
}

#endif
