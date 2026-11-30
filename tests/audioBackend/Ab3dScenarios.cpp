// Ab3dScenarios.cpp -- see Ab3dScenarios.h.
#include "Ab3dScenarios.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <functional>

using namespace AbHarness;

namespace Ab3dScenarios
{
    namespace
    {
        std::atomic<int> s_eos3d(0);
        std::atomic<int> s_eos2d(0);
        void MILESCALL onEos3d(H3DSAMPLE) { ++s_eos3d; }
        void MILESCALL onEos2d(HSAMPLE) { ++s_eos2d; }

        struct Ctx
        {
            Runner *r;
            const MilesApi *a;
            HPROVIDER provider;
            H3DPOBJECT listener;
            std::vector<Row> *rows;
            const Options *o;
        };

        std::string pcmText(const std::vector<int16_t> &pcm)
        {
            char b[64];
            std::snprintf(b, sizeof(b), "fnv=%08x n=%zu", AbScenarios::pcmHash(pcm), pcm.size() / 2);
            return b;
        }
        std::string g(double v) { return fmt("%g", v); }
        std::string pos(float x, float y, float z) { return g(x) + "," + g(y) + "," + g(z); }

        void addRow(Ctx &c, const std::string &group, const std::string &rest, const Measure &m, const std::string &extra, bool pcm)
        {
            Row r;
            r.id = c.o->prefix + "_" + group + (rest.empty() ? std::string() : " " + rest);
            r.left = m.left; r.right = m.right; r.frames = m.frames;
            r.extra = extra;
            if (pcm)
            {
                r.extra += (r.extra.empty() ? "" : " ") + pcmText(m.pcm);
                r.comparePcm = true;
            }
            r.pcm = m.pcm;                     // steady rows too (only comparePcm rows are compared)
            std::printf("  %-52s L %6d R %6d frames %6d  %s%s\n", r.id.c_str(), r.left, r.right, r.frames, r.extra.c_str(),
                        m.frames == 0 && !pcm && m.steady < 0.98 ? (" (NOT STEADY " + fmt("%.3f", m.steady) + ")").c_str() : "");
            c.rows->push_back(r);
        }
        void addText(Ctx &c, const std::string &group, const std::string &rest, const std::string &text)
        {
            Measure none;
            addRow(c, group, rest, none, text, false);
        }

        void setListener(Ctx &c, const float p[3], const float f[3], const float u[3])
        {
            c.a->AIL_set_3D_position(c.listener, p[0], p[1], p[2]);
            c.a->AIL_set_3D_velocity_vector(c.listener, 0.0f, 0.0f, 0.0f);
            c.a->AIL_set_3D_orientation(c.listener, f[0], f[1], f[2], u[0], u[1], u[2]);
        }
        void defaultListener(Ctx &c)
        {
            static const float p[3] = { 0.0f, 0.0f, 0.0f }, f[3] = { 0.0f, 0.0f, 1.0f }, u[3] = { 0.0f, 1.0f, 0.0f };
            setListener(c, p, f, u);
        }

        void end3d(Ctx &c, H3DSAMPLE t)
        {
            c.a->AIL_end_3D_sample(t);
            c.a->AIL_release_3D_sample_handle(t);
        }

        H3DSAMPLE loop3d(Ctx &c, const std::vector<uint8_t> &image, float x, float y, float z, float volume = 1.0f, float maxD = 16.0f, float minD = 2.0f)
        {
            Voice3d v;
            v.data = image.data();             // the caller's image outlives the voice (Miles keeps the pointer)
            v.loops = 0; v.volume = volume; v.maxDistance = maxD; v.minDistance = minD;
            v.position[0] = x; v.position[1] = y; v.position[2] = z;
            return start3d(c.a, c.provider, v, nullptr);
        }

        // a 3D one shot (started under AIL_lock), measured from the first to the last non-zero output frame
        Measure oneShot3d(Ctx &c, const Voice3d &v, const std::function<void(H3DSAMPLE)> &afterStart = std::function<void(H3DSAMPLE)>())
        {
            Backend &b = c.r->backend();
            b.waitFrames(b.pipelineFrames());
            b.clear();
            c.a->AIL_lock();
            const H3DSAMPLE t = start3d(c.a, c.provider, v, nullptr);
            if (afterStart) afterStart(t);
            c.a->AIL_unlock();
            for (int guard = 0; guard < 40000 && c.a->AIL_3D_sample_status(t) != SMP_DONE; ++guard)
                b.idle();
            b.waitFrames(b.pipelineFrames() + 64);
            const Measure m = analyseOneShot(b.frames(0, b.frameCount()));
            end3d(c, t);
            return m;
        }

        std::vector<uint8_t> impulseTrain(int period, int16_t value)
        {
            std::vector<int16_t> s(static_cast<size_t>(period), 0);
            s[0] = value;
            return wavImage(s, 22050);
        }

        // ---------------------------------------------------------------------------------------------- pan
        void pan(Ctx &c)
        {
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            const H3DSAMPLE t = loop3d(c, level, 0.0f, 0.0f, 1.0f);
            const int step = c.o->coarse ? 30 : 5;
            for (int az = 0; az < 360; az += step)
            {
                const double rad = az * 3.14159265358979323846 / 180.0;
                // on a 1/1024 grid: exact floats on every build (the angle is a hair off the round number)
                const float x = static_cast<float>(std::floor(std::sin(rad) * 1024.0 + 0.5) / 1024.0);
                const float z = static_cast<float>(std::floor(std::cos(rad) * 1024.0 + 0.5) / 1024.0);
                const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_position(t, x, 0.0f, z); });
                addRow(c, "pan", "az=" + std::to_string(az), m, "p=" + pos(x, 0.0f, z), false);
            }
            struct P { float x, y, z; };
            static const P points[] = {
                { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 0.5f, 1.0f }, { 0.0f, 1.0f, 1.0f }, { 0.0f, 3.0f, 1.0f }, { 1.0f, 1.0f, 0.0f }, { 1.0f, 3.0f, 0.0f },
                { 1.0f, -1.0f, 1.0f }, { -1.0f, 2.0f, -1.0f }, { 0.5f, -0.5f, -1.0f }, { 1.0f, 1.0f, -1.0f }, { 2.0f, 1.0f, 0.0f }, { 0.0f, 2.0f, -1.0f },
                { 1.0f, 0.0f, 0.0009765625f }, { 1.0f, 0.0f, -0.0009765625f }, { 0.0009765625f, 0.0f, -1.0f }, { -0.0009765625f, 0.0f, -1.0f }, { 0.0f, 0.0f, 0.0f },
                { 0.0f, 0.0009765625f, 0.0f }, { 3.0f, 0.0f, 4.0f }, { 0.25f, 0.0f, 0.25f }, { 6.0f, 0.0f, -2.0f }, { -0.5f, 0.0f, 1.5f }, { 0.0f, 0.0f, 7.0f },
                { 0.0f, 0.0f, -7.0f }, { 0.0f, 0.0f, 0.0009765625f }, { 0.0f, 0.0f, -0.0009765625f } };
            end3d(c, t);
            // every point on a fresh voice (a voice moved behind on the left can stop sounding: the "moving" rows below)
            const size_t count = c.o->coarse ? 2 : sizeof(points) / sizeof(points[0]);
            for (size_t i = 0; i < count; ++i)
            {
                const P &p = points[i];
                H3DSAMPLE f = 0;
                const Measure m = c.r->steady([&]() { f = loop3d(c, level, p.x, p.y, p.z); });
                end3d(c, f);
                addRow(c, "pan", "p=" + pos(p.x, p.y, p.z), m, "", false);
            }
            if (!c.o->coarse)
            {
                const int fresh[] = { 215, 225, 240, 270, 300, 330 };
                for (size_t i = 0; i < sizeof(fresh) / sizeof(fresh[0]); ++i)
                {
                    const double rad = fresh[i] * 3.14159265358979323846 / 180.0;
                    const float x = static_cast<float>(std::floor(std::sin(rad) * 1024.0 + 0.5) / 1024.0);
                    const float z = static_cast<float>(std::floor(std::cos(rad) * 1024.0 + 0.5) / 1024.0);
                    H3DSAMPLE f = 0;
                    const Measure m = c.r->steady([&]() { f = loop3d(c, level, x, 0.0f, z); });
                    end3d(c, f);
                    addRow(c, "pan", "fresh az=" + std::to_string(fresh[i]), m, "p=" + pos(x, 0.0f, z), false);
                }
            }
        }

        // ---------------------------------------------------------------------------------------------- the listener's orientation and position
        void orient(Ctx &c)
        {
            struct O { const char *name; float l[3]; float f[3]; float u[3]; };
            static const O orients[] = {
                { "fwd+x", { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
                { "fwd-z", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } },
                { "roll", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } },
                { "flip", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, -1.0f, 0.0f } },
                { "yaw", { 0.0f, 0.0f, 0.0f }, { 0.6f, 0.0f, 0.8f }, { 0.0f, 1.0f, 0.0f } },
                { "pitch", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.6f, 0.8f }, { 0.0f, 0.8f, -0.6f } },
                { "scaled", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 0.0f, 3.0f, 0.0f } },
                { "skew", { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.5f, 1.0f, 0.0f } },
                { "far1", { 100.5f, -20.0f, 3000.25f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } },
                { "far2", { 5000.25f, 10.0f, -3000.5f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } },
                { "far3", { -7000.0f, 0.0f, 7000.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } },
            };
            static const float offsets[][3] = { { 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f },
                                                { 0.0f, -1.0f, 0.0f }, { 0.5f, 0.0f, 0.875f }, { 0.75f, 0.5f, -0.25f } };
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            const H3DSAMPLE t = loop3d(c, level, 0.0f, 0.0f, 1.0f);
            const size_t no = c.o->coarse ? 3 : sizeof(orients) / sizeof(orients[0]);
            const size_t ns = c.o->coarse ? 4 : sizeof(offsets) / sizeof(offsets[0]);
            for (size_t i = 0; i < no; ++i)
                for (size_t k = 0; k < ns; ++k)
                {
                    const O &o = orients[i];
                    const float x = o.l[0] + offsets[k][0], y = o.l[1] + offsets[k][1], z = o.l[2] + offsets[k][2];
                    const Measure m = c.r->steady([&]() {
                        setListener(c, o.l, o.f, o.u);
                        c.a->AIL_set_3D_position(t, x, y, z);
                    });
                    addRow(c, "orient", std::string(o.name) + " s=" + pos(offsets[k][0], offsets[k][1], offsets[k][2]), m, "p=" + pos(x, y, z), false);
                }
            defaultListener(c);
            end3d(c, t);
        }

        // ---------------------------------------------------------------------------------------------- distances and rolloff
        void dist(Ctx &c)
        {
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            const H3DSAMPLE t = loop3d(c, level, 0.0f, 0.0f, 1.0f, 1.0f, 8.0f, 2.0f);
            struct D { float rolloff, maxD, minD, x, y, z; };
            static const D fine[] = {
                { 0.0f, 8, 2, 0, 0, 0.5f }, { 0.0f, 8, 2, 0, 0, 7.875f }, { 0.0f, 8, 2, 0, 0, 8.0f }, { 0.0f, 8, 2, 0, 0, 8.0078125f }, { 0.0f, 8, 2, 0, 0, 8.125f },
                { 0.0f, 8, 2, 0, 0, 9.0f }, { 0.0f, 32, 8, 0, 0, 31.5f }, { 0.0f, 32, 8, 0, 0, 32.0f }, { 0.0f, 32, 8, 0, 0, 32.03125f }, { 0.0f, 32, 8, 0, 0, 40.0f },
                { 0.0f, 128, 32, 0, 0, 100.0f }, { 0.0f, 128, 32, 0, 0, 128.0f }, { 0.0f, 128, 32, 0, 0, 128.125f }, { 0.0f, 2, 8, 0, 0, 1.0f },
                { 0.0f, 2, 8, 0, 0, 3.0f }, { 0.0f, 2, 8, 0, 0, 9.0f }, { 0.0f, 8, 2, 4.8f, 0, 6.4f }, { 0.0f, 8, 2, 4, 4, 4 }, { 0.0f, 8, 2, 8.0f, 0, 0 },
                { 0.0f, 8, 2, -8.0078125f, 0, 0 }, { 0.0f, 8, 8, 0, 0, 8.0f }, { 0.0f, 8, 8, 0, 0, 7.0f }, { 1.0f, 8, 2, 0, 0, 3.0f }, { 1.0f, 8, 2, 0, 0, 5.0f },
                { 1.0f, 32, 8, 10.0f, 0, 0 }, { 1.0f, 32, 8, 20.0f, 0, 0 }, { 1.0f, 32, 8, 32.0f, 0, 0 }, { 1.0f, 8, 8, 4.0f, 0, 0 }, { 1.0f, 2, 8, 1.0f, 0, 0 },
            };
            const size_t nf = c.o->coarse ? 6 : sizeof(fine) / sizeof(fine[0]);
            for (size_t i = 0; i < nf; ++i)
            {
                const D &d = fine[i];
                const Measure m = c.r->steady([&]() {
                    c.a->AIL_set_3D_rolloff_factor(c.provider, d.rolloff);
                    c.a->AIL_set_3D_sample_distances(t, d.maxD, d.minD);
                    c.a->AIL_set_3D_position(t, d.x, d.y, d.z);
                });
                addRow(c, "dist", "r=" + g(d.rolloff) + " max=" + g(d.maxD) + " min=" + g(d.minD) + " p=" + pos(d.x, d.y, d.z), m, "", false);
            }
            if (!c.o->coarse)
            {
                // the rolloff law at full right (gain resolution 1/2048 of the full scale)
                const float rolloffs[] = { 0.5f, 1.0f, 2.0f, 3.75f };
                const float distances[] = { 1.0f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.5f, 8.0f };
                for (size_t i = 0; i < 4; ++i)
                    for (size_t k = 0; k < 8; ++k)
                    {
                        const Measure m = c.r->steady([&]() {
                            c.a->AIL_set_3D_rolloff_factor(c.provider, rolloffs[i]);
                            c.a->AIL_set_3D_sample_distances(t, 8.0f, 2.0f);
                            c.a->AIL_set_3D_position(t, distances[k], 0.0f, 0.0f);
                        });
                        addRow(c, "dist", "r=" + g(rolloffs[i]) + " max=8 min=2 p=" + pos(distances[k], 0.0f, 0.0f), m, "", false);
                    }
            }
            c.a->AIL_set_3D_rolloff_factor(c.provider, 0.0f);
            end3d(c, t);
        }

        // ---------------------------------------------------------------------------------------------- volume
        void vol(Ctx &c)
        {
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            const H3DSAMPLE t = loop3d(c, level, 1.0f, 0.0f, 0.0f);
            std::vector<float> volumes;
            for (int k = 0; k <= 64; k += c.o->coarse ? 16 : 1) volumes.push_back(static_cast<float>(k) * 0.015625f);
            const float literals[] = { 0.37f, 0.73f, 0.95f, 0.02f, 0.01f, 1.25f, 2.0f, -0.5f };
            for (size_t i = 0; i < (c.o->coarse ? 2u : sizeof(literals) / sizeof(literals[0])); ++i) volumes.push_back(literals[i]);
            for (size_t i = 0; i < volumes.size(); ++i)
            {
                const float v = volumes[i];
                const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_position(t, 1.0f, 0.0f, 0.0f); c.a->AIL_set_3D_sample_volume(t, v); });
                addRow(c, "vol", "p=1,0,0 v=" + fmtFloatBits(v), m, "", false);
            }
            struct VP { float x, y, z, v; };
            static const VP others[] = { { 0, 0, 1, 0.25f }, { 0, 0, 1, 0.5f }, { 0, 0, 1, 0.75f }, { 0, 0, 1, 0.95f }, { 0.5f, 0, 0.875f, 0.5f }, { 0.5f, 0, 0.875f, 0.75f },
                                         { -1, 0, 0, 0.3f }, { 0.5f, 0, -0.875f, 0.6f } };
            for (size_t i = 0; i < (c.o->coarse ? 2u : sizeof(others) / sizeof(others[0])); ++i)
            {
                const VP &p = others[i];
                const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_position(t, p.x, p.y, p.z); c.a->AIL_set_3D_sample_volume(t, p.v); });
                addRow(c, "vol", "p=" + pos(p.x, p.y, p.z) + " v=" + fmtFloatBits(p.v), m, "", false);
            }
            end3d(c, t);
        }

        // ---------------------------------------------------------------------------------------------- obstruction
        void obst(Ctx &c)
        {
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            const H3DSAMPLE t = loop3d(c, level, 1.0f, 0.0f, 0.0f, 1.0f, 8.0f, 2.0f);
            std::vector<float> amounts;
            for (int k = 0; k <= 32; k += c.o->coarse ? 8 : 1) amounts.push_back(static_cast<float>(k) * 0.03125f);
            amounts.push_back(0.6f);
            amounts.push_back(0.95f);
            for (size_t i = 0; i < amounts.size(); ++i)
            {
                const float o = amounts[i];
                const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_sample_obstruction(t, o); });
                addRow(c, "obst", "p=1,0,0 o=" + fmtFloatBits(o), m, "", false);
            }
            struct K { float x, y, z, v, o, rolloff; };
            static const K combos[] = { { 1, 0, 0, 0.5f, 0.6f, 0.0f }, { 1, 0, 0, 0.75f, 0.25f, 0.0f }, { 5, 0, 0, 1.0f, 0.6f, 1.0f }, { 0, 0, 1, 1.0f, 0.6f, 0.0f },
                                        { 0.5f, 0, 0.875f, 1.0f, 0.6f, 0.0f }, { 0.5f, 0, 0.875f, 0.37f, 0.95f, 0.0f }, { 3, 0, 0, 0.73f, 0.6f, 2.0f } };
            for (size_t i = 0; i < (c.o->coarse ? 1u : sizeof(combos) / sizeof(combos[0])); ++i)
            {
                const K &k = combos[i];
                const Measure m = c.r->steady([&]() {
                    c.a->AIL_set_3D_rolloff_factor(c.provider, k.rolloff);
                    c.a->AIL_set_3D_position(t, k.x, k.y, k.z);
                    c.a->AIL_set_3D_sample_volume(t, k.v);
                    c.a->AIL_set_3D_sample_obstruction(t, k.o);
                });
                addRow(c, "obst", "p=" + pos(k.x, k.y, k.z) + " v=" + g(k.v) + " o=" + g(k.o) + " r=" + g(k.rolloff), m, "", false);
            }
            c.a->AIL_set_3D_rolloff_factor(c.provider, 0.0f);
            end3d(c, t);
        }

        // ---------------------------------------------------------------------------------------------- the input value
        void input(Ctx &c)
        {
            const int16_t values[] = { 32767, 16384, 1000, 7, 1, -1, -7, -16384, -32768 };
            struct P { float x, y, z; const char *name; };
            static const P where[] = { { 0, 0, 1, "p=0,0,1" }, { 1, 0, 0, "p=1,0,0" }, { 0.5f, 0, 0.875f, "p=0.5,0,0.875" } };
            for (size_t w = 0; w < (c.o->coarse ? 1u : 3u); ++w)
                for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
                {
                    const std::vector<uint8_t> image = wavImage(dc(2205, values[i]), 22050);
                    H3DSAMPLE t = 0;
                    const Measure m = c.r->steady([&]() { t = loop3d(c, image, where[w].x, where[w].y, where[w].z); });
                    end3d(c, t);
                    addRow(c, "input", std::string(where[w].name) + " in=" + std::to_string(values[i]), m, "", false);
                }
        }

        // ---------------------------------------------------------------------------------------------- occlusion
        void occl(Ctx &c)
        {
            const std::vector<uint8_t> level = wavImage(dc(2205, 16384), 22050);
            {
                const H3DSAMPLE t = loop3d(c, level, 1.0f, 0.0f, 0.0f);
                std::vector<float> amounts;
                for (int k = 1; k <= 16; k += c.o->coarse ? 5 : 1) amounts.push_back(static_cast<float>(k) * 0.0625f);
                amounts.push_back(0.6f); amounts.push_back(0.95f); amounts.push_back(0.99f);
                for (size_t i = 0; i < amounts.size(); ++i)
                {
                    const float o = amounts[i];
                    const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_sample_occlusion(t, o); });
                    addRow(c, "occl", "dc p=1,0,0 o=" + fmtFloatBits(o), m, "", false);
                }
                c.a->AIL_set_3D_sample_occlusion(t, 0.0f);
                end3d(c, t);
            }
            if (!c.o->coarse)
            {
                const H3DSAMPLE t = loop3d(c, level, 0.0f, 0.0f, 1.0f);
                const float amounts[] = { 0.5f, 0.95f, 1.0f };
                for (size_t i = 0; i < 3; ++i)
                {
                    const Measure m = c.r->steady([&]() { c.a->AIL_set_3D_sample_occlusion(t, amounts[i]); });
                    addRow(c, "occl", "dc p=0,0,1 o=" + g(amounts[i]), m, "", false);
                }
                end3d(c, t);
                const int16_t values[] = { 1000, -1000, 32767, -32768, 7, -7, 100 };
                for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
                {
                    const std::vector<uint8_t> image = wavImage(dc(2205, values[i]), 22050);
                    H3DSAMPLE v = 0;
                    const Measure m = c.r->steady([&]() {
                        v = loop3d(c, image, 1.0f, 0.0f, 0.0f);
                        c.a->AIL_set_3D_sample_occlusion(v, 0.95f);
                    });
                    end3d(c, v);
                    addRow(c, "occl", "dc p=1,0,0 o=0.95 in=" + std::to_string(values[i]), m, "", false);
                }
            }
            // impulse responses: a looping impulse train, one period aligned at its peak
            struct I { const char *name; int period; int rate; int16_t value; float x, y, z; float occlusion, obstruction, volume; size_t outPeriod; };
            static const I trains[] = {
                { "o=0", 2205, 22050, 16384, 1, 0, 0, 0.0f, 0.0f, 1.0f, 2205 },
                { "o=0.95", 2205, 22050, 16384, 1, 0, 0, 0.95f, 0.0f, 1.0f, 2205 },
                { "o=0.6", 2205, 22050, 16384, 1, 0, 0, 0.6f, 0.0f, 1.0f, 2205 },
                { "o=1", 2205, 22050, 16384, 1, 0, 0, 1.0f, 0.0f, 1.0f, 2205 },
                { "o=0.125", 2205, 22050, 16384, 1, 0, 0, 0.125f, 0.0f, 1.0f, 2205 },
                { "o=0.25", 2205, 22050, 16384, 1, 0, 0, 0.25f, 0.0f, 1.0f, 2205 },
                { "o=0.5", 2205, 22050, 16384, 1, 0, 0, 0.5f, 0.0f, 1.0f, 2205 },
                { "o=0.75", 2205, 22050, 16384, 1, 0, 0, 0.75f, 0.0f, 1.0f, 2205 },
                { "o=0.875", 2205, 22050, 16384, 1, 0, 0, 0.875f, 0.0f, 1.0f, 2205 },
                { "o=0.95 in=-16384", 2205, 22050, -16384, 1, 0, 0, 0.95f, 0.0f, 1.0f, 2205 },
                { "o=0.95 in=32767", 2205, 22050, 32767, 1, 0, 0, 0.95f, 0.0f, 1.0f, 2205 },
                { "o=0.95 p=0.5,0,0.875", 2205, 22050, 16384, 0.5f, 0, 0.875f, 0.95f, 0.0f, 1.0f, 2205 },
                { "o=0.95 rate=44100", 4410, 44100, 16384, 1, 0, 0, 0.95f, 0.0f, 1.0f, 2205 },
                { "o=0.95 rate=11025", 1102, 11025, 16384, 1, 0, 0, 0.95f, 0.0f, 1.0f, 2204 },
                { "o=0.95 obst=0.6", 2205, 22050, 16384, 1, 0, 0, 0.95f, 0.6f, 1.0f, 2205 },
                { "o=0.95 v=0.5", 2205, 22050, 16384, 1, 0, 0, 0.95f, 0.0f, 0.5f, 2205 },
            };
            const size_t nt = c.o->coarse ? 2 : sizeof(trains) / sizeof(trains[0]);
            for (size_t i = 0; i < nt; ++i)
            {
                const I &k = trains[i];
                const std::vector<uint8_t> image = impulseTrain(k.period, k.value);
                Voice3d v;
                v.image = image; v.loops = 0; v.rate = k.rate; v.maxDistance = 16.0f; v.minDistance = 2.0f;
                v.position[0] = k.x; v.position[1] = k.y; v.position[2] = k.z;
                v.occlusion = k.occlusion; v.obstruction = k.obstruction; v.volume = k.volume;
                H3DSAMPLE t = 0;
                Measure m = c.r->steady([&]() { t = start3d(c.a, c.provider, v, nullptr); }, false, 3 * k.outPeriod + 64);
                end3d(c, t);
                Measure p;
                p.pcm = alignedPeriod(m.pcm, 1, k.outPeriod, 16);          // every train is on the right of the listener (R >= L)
                p.left = modeOf(p.pcm, 0, false);
                p.right = modeOf(p.pcm, 1, false);
                // the first values after the lead (right channel), for reading the row
                std::string head;
                for (size_t f = 16; f < 40 && 2 * f + 1 < p.pcm.size(); ++f) head += (head.empty() ? "" : ",") + std::to_string(p.pcm[2 * f + 1]);
                addRow(c, "occl", std::string("impulse ") + k.name, p, "head=" + head, true);
            }
            // step responses (one shots: the filter state at the start, the end)
            struct S { float occlusion; int16_t value; };
            static const S steps[] = { { 0.95f, 16384 }, { 0.5f, 16384 }, { 1.0f, 16384 }, { 0.95f, -12000 } };
            for (size_t i = 0; i < (c.o->coarse ? 1u : sizeof(steps) / sizeof(steps[0])); ++i)
            {
                Voice3d v;
                v.image = wavImage(dc(4000, steps[i].value), 22050);
                v.position[0] = 1.0f; v.position[1] = 0.0f; v.position[2] = 0.0f;
                v.occlusion = steps[i].occlusion;
                const Measure m = oneShot3d(c, v);
                addRow(c, "occl", "step o=" + g(steps[i].occlusion) + " in=" + std::to_string(steps[i].value), m, "", true);
            }
        }

        // ---------------------------------------------------------------------------------------------- the frames an occluded voice plays
        // One shots and loops of a ramp (on the left: the index of every frame can be read back) with the occlusion filter on: which source frames
        // the filtered voice plays (an occluded voice is processed in blocks of source frames).
        void occlen(Ctx &c)
        {
            struct L { int frames; int rate; int loops; float occlusion; };
            static const L cases[] = {
                { 4000, 22050, 1, 0.0f }, { 4000, 22050, 1, 0.0625f }, { 4000, 22050, 1, 0.001f }, { 500, 22050, 1, 0.0625f }, { 1000, 22050, 1, 0.0625f },
                { 2000, 22050, 1, 0.0625f }, { 2096, 22050, 1, 0.0625f }, { 2097, 22050, 1, 0.0625f }, { 2200, 22050, 1, 0.0625f }, { 3000, 22050, 1, 0.0625f },
                { 4192, 22050, 1, 0.0625f }, { 5000, 22050, 1, 0.0625f }, { 8000, 22050, 1, 0.0625f }, { 4000, 44100, 1, 0.0625f }, { 4000, 11025, 1, 0.0625f },
                { 4000, 30000, 1, 0.0625f }, { 3000, 22050, 2, 0.0625f }, { 1500, 22050, 3, 0.0625f }, { 2500, 22050, 2, 0.0625f }, { 4000, 22050, 1, 0.95f },
                { 3500, 22050, 1, 0.0625f }, { 6000, 22050, 1, 0.0625f },
            };
            for (size_t i = 0; i < (c.o->coarse ? 2u : sizeof(cases) / sizeof(cases[0])); ++i)
            {
                const L &k = cases[i];
                Voice3d v;
                v.image = wavImage(ramp(k.frames), 22050);
                v.rate = k.rate; v.loops = k.loops; v.occlusion = k.occlusion;
                v.position[0] = -1.0f; v.position[1] = 0.0f; v.position[2] = 0.0f;
                const Measure m = oneShot3d(c, v);
                int a = 0, b = 0;
                const std::string j = rampJumps(m, a, b);
                addRow(c, "occlen", "n=" + std::to_string(k.frames) + " rate=" + std::to_string(k.rate) + " loops=" + std::to_string(k.loops) + " o=" + g(k.occlusion), m,
                       "first=" + std::to_string(a) + " last=" + std::to_string(b) + " jumps=" + j, true);
            }
            // a loop that is longer than the block, its period in the output (the index sequence jumps), steady, with the filter on and off again
            const std::vector<uint8_t> r3000 = wavImage(ramp(3000), 22050);
            H3DSAMPLE t = 0;
            const float amounts[] = { 0.0625f, 0.0f, 0.5f };
            for (size_t i = 0; i < (c.o->coarse ? 1u : 3u); ++i)
            {
                const Measure m = c.r->steady([&]() {
                    if (!t) t = loop3d(c, r3000, -1.0f, 0.0f, 0.0f);
                    c.a->AIL_set_3D_sample_occlusion(t, amounts[i]);
                }, false, 9000);
                int a = 0, b = 0;
                const std::string j = rampJumps(m, a, b);
                addRow(c, "occlen", "loop n=3000 o=" + g(amounts[i]), Measure(), "jumps=" + j, false);
            }
            if (t) end3d(c, t);
        }

        // ---------------------------------------------------------------------------------------------- the resampler of a 3D voice, loops
        void rate(Ctx &c)
        {
            const std::vector<uint8_t> rampWav = wavImage(ramp(4000), 22050);
            struct R { int rate; float x, y, z; float volume; int loops; };
            static const R cases[] = { { 22050, -1, 0, 0, 1.0f, 1 }, { 11025, -1, 0, 0, 1.0f, 1 }, { 30000, -1, 0, 0, 1.0f, 1 }, { 44100, -1, 0, 0, 1.0f, 1 },
                                       { 8000, -1, 0, 0, 1.0f, 1 }, { 60000, -1, 0, 0, 1.0f, 1 }, { 24640, -1, 0, 0, 1.0f, 1 }, { 30000, 0.5f, 0, 0.875f, 1.0f, 1 },
                                       { 22050, -1, 0, 0, 0.5f, 1 }, { 22050, 0, 0, 1, 1.0f, 1 }, { 22050, -1, 0, 0, 1.0f, 2 }, { 22050, -1, 0, 0, 1.0f, 3 },
                                       { 30000, -1, 0, 0, 1.0f, 2 } };
            for (size_t i = 0; i < (c.o->coarse ? 2u : sizeof(cases) / sizeof(cases[0])); ++i)
            {
                const R &k = cases[i];
                Voice3d v;
                v.image = rampWav; v.rate = k.rate; v.volume = k.volume; v.loops = k.loops;
                v.position[0] = k.x; v.position[1] = k.y; v.position[2] = k.z;
                const Measure m = oneShot3d(c, v);
                int a = 0, b = 0;
                const std::string j = rampJumps(m, a, b);
                addRow(c, "rate", "rate=" + std::to_string(k.rate) + " p=" + pos(k.x, k.y, k.z) + " v=" + g(k.volume) + " loops=" + std::to_string(k.loops), m,
                       "first=" + std::to_string(a) + " last=" + std::to_string(b), true);
            }
        }

        // ---------------------------------------------------------------------------------------------- offsets
        void offset(Ctx &c)
        {
            const std::vector<uint8_t> rampWav = wavImage(ramp(4000), 22050);
            {
                const H3DSAMPLE t = c.a->AIL_allocate_3D_sample_handle(c.provider);
                c.a->AIL_set_3D_sample_file(t, rampWav.data());
                std::string text = "file=" + std::to_string(c.a->AIL_3D_sample_offset(t));
                const int32_t sets[] = { 2000, 2001, 3, 7999, 8000, 9000, 0 };
                for (size_t i = 0; i < sizeof(sets) / sizeof(sets[0]); ++i)
                {
                    c.a->AIL_set_3D_sample_offset(t, static_cast<uint32_t>(sets[i]));
                    text += " set(" + std::to_string(sets[i]) + ")=" + std::to_string(c.a->AIL_3D_sample_offset(t));
                }
                c.a->AIL_release_3D_sample_handle(t);
                addText(c, "offset", "readback", text);
            }
            struct O { int32_t bytes; bool afterStart; };
            static const O cases[] = { { 2000, false }, { 2001, true }, { 6000, true }, { 2000, true }, { 7998, true } };
            for (size_t i = 0; i < (c.o->coarse ? 1u : sizeof(cases) / sizeof(cases[0])); ++i)
            {
                const O &k = cases[i];
                Voice3d v;
                v.image = rampWav;
                v.position[0] = -1.0f; v.position[1] = 0.0f; v.position[2] = 0.0f;
                Measure m;
                if (k.afterStart)
                    m = oneShot3d(c, v, [&](H3DSAMPLE t) { c.a->AIL_set_3D_sample_offset(t, static_cast<uint32_t>(k.bytes)); });
                else
                {
                    // set between the file and the start: AIL_start_3D_sample may rewind
                    Backend &b = c.r->backend();
                    b.waitFrames(b.pipelineFrames());
                    b.clear();
                    c.a->AIL_lock();
                    const H3DSAMPLE t = c.a->AIL_allocate_3D_sample_handle(c.provider);
                    c.a->AIL_set_3D_sample_file(t, rampWav.data());
                    c.a->AIL_set_3D_sample_volume(t, 1.0f);
                    c.a->AIL_set_3D_sample_effects_level(t, 0.0f);
                    c.a->AIL_set_3D_sample_playback_rate(t, 22050);
                    c.a->AIL_set_3D_position(t, -1.0f, 0.0f, 0.0f);
                    c.a->AIL_set_3D_velocity_vector(t, 0.0f, 0.0f, 0.0f);
                    c.a->AIL_set_3D_sample_distances(t, 8.0f, 2.0f);
                    c.a->AIL_set_3D_sample_offset(t, static_cast<uint32_t>(k.bytes));
                    c.a->AIL_start_3D_sample(t);
                    c.a->AIL_unlock();
                    for (int guard = 0; guard < 40000 && c.a->AIL_3D_sample_status(t) != SMP_DONE; ++guard) b.idle();
                    b.waitFrames(b.pipelineFrames() + 64);
                    m = analyseOneShot(b.frames(0, b.frameCount()));
                    end3d(c, t);
                }
                int a = 0, e = 0;
                const std::string j = rampJumps(m, a, e);
                addRow(c, "offset", "set=" + std::to_string(k.bytes) + (k.afterStart ? " after start" : " before start"), m,
                       "first=" + std::to_string(a) + " last=" + std::to_string(e) + " jumps=" + j, true);
            }
        }

        // ---------------------------------------------------------------------------------------------- a handle through its life
        void state(Ctx &c)
        {
            const std::vector<uint8_t> rampWav = wavImage(ramp(4000), 22050);
            const std::vector<uint8_t> at30k = wavImage(ramp(3000), 30000);
            Backend &b = c.r->backend();
            std::string t;
            const H3DSAMPLE s = c.a->AIL_allocate_3D_sample_handle(c.provider);
            t += "allocate: status=" + std::to_string(c.a->AIL_3D_sample_status(s)) + " volume=" + fmtFloatBits(c.a->AIL_3D_sample_volume(s))
                 + " effects=" + fmtFloatBits(c.a->AIL_3D_sample_effects_level(s)) + " offset=" + std::to_string(c.a->AIL_3D_sample_offset(s));
            const int ok = c.a->AIL_set_3D_sample_file(s, at30k.data());
            t += " file30k: ok=" + std::to_string(ok) + " status=" + std::to_string(c.a->AIL_3D_sample_status(s)) + " rate=" + std::to_string(c.a->AIL_3D_sample_playback_rate(s))
                 + " offset=" + std::to_string(c.a->AIL_3D_sample_offset(s));
            c.a->AIL_set_3D_sample_file(s, rampWav.data());
            c.a->AIL_set_3D_sample_volume(s, 0.0f);
            c.a->AIL_set_3D_position(s, -1.0f, 0.0f, 0.0f);
            c.a->AIL_set_3D_sample_distances(s, 8.0f, 2.0f);
            s_eos3d = 0;
            c.a->AIL_register_3D_EOS_callback(s, &onEos3d);
            c.a->AIL_start_3D_sample(s);
            t += " start: status=" + std::to_string(c.a->AIL_3D_sample_status(s));
            for (int guard = 0; guard < 40000 && c.a->AIL_3D_sample_status(s) != SMP_DONE; ++guard) b.idle();
            b.waitFrames(b.pipelineFrames());
            t += " done: status=" + std::to_string(c.a->AIL_3D_sample_status(s)) + " offset=" + std::to_string(c.a->AIL_3D_sample_offset(s)) + " eos=" + std::to_string(s_eos3d.load());
            c.a->AIL_start_3D_sample(s);
            const uint32_t restarted = c.a->AIL_3D_sample_status(s);
            c.a->AIL_stop_3D_sample(s);
            const uint32_t stopped = c.a->AIL_3D_sample_status(s);
            t += " restart: status=" + std::to_string(restarted) + " stop: status=" + std::to_string(stopped);
            c.a->AIL_end_3D_sample(s);
            t += " end: status=" + std::to_string(c.a->AIL_3D_sample_status(s)) + " offset=" + std::to_string(c.a->AIL_3D_sample_offset(s)) + " eos=" + std::to_string(s_eos3d.load());
            c.a->AIL_start_3D_sample(s);
            c.a->AIL_end_3D_sample(s);
            t += " end_playing: status=" + std::to_string(c.a->AIL_3D_sample_status(s)) + " eos=" + std::to_string(s_eos3d.load());
            c.a->AIL_start_3D_sample(s);
            c.a->AIL_release_3D_sample_handle(s);
            t += " release_playing: eos=" + std::to_string(s_eos3d.load());
            b.waitFrames(b.pipelineFrames());
            t += " later: eos=" + std::to_string(s_eos3d.load());
            addText(c, "state", "life", t);

            // a one shot with a loop count and its callback count
            s_eos3d = 0;
            Voice3d v;
            v.image = rampWav; v.loops = 2; v.volume = 0.0f;
            v.position[0] = -1.0f; v.position[1] = 0.0f; v.position[2] = 0.0f;
            const H3DSAMPLE u = start3d(c.a, c.provider, v, &onEos3d);
            for (int guard = 0; guard < 40000 && c.a->AIL_3D_sample_status(u) != SMP_DONE; ++guard) b.idle();
            b.waitFrames(b.pipelineFrames());
            addText(c, "state", "loops=2", "status=" + std::to_string(c.a->AIL_3D_sample_status(u)) + " eos=" + std::to_string(s_eos3d.load()) + " offset=" + std::to_string(c.a->AIL_3D_sample_offset(u)));
            c.a->AIL_register_3D_EOS_callback(u, nullptr);
            end3d(c, u);
        }

        // ---------------------------------------------------------------------------------------------- sums
        void mix(Ctx &c)
        {
            struct M { const char *name; int16_t a; float ax; float az; int16_t b; float bx; float bz; bool b2d; float bv; };
            static const M cases[] = {
                { "3d 32767 right + 3d 32767 right", 32767, 1, 0, 32767, 1, 0, false, 1.0f },
                { "3d 16384 right + 3d 16384 left", 16384, 1, 0, 16384, -1, 0, false, 1.0f },
                { "3d -7 centre + 2d 7 v=0.5", -7, 0, 1, 7, 0, 0, true, 0.5f },
                { "3d 20000 right + 2d 20000 v=1", 20000, 1, 0, 20000, 0, 0, true, 1.0f },
                { "3d 12345 side + 3d -3000 back", 12345, 0.5f, 0.875f, -3000, 0, -1, false, 1.0f },
            };
            for (size_t i = 0; i < (c.o->coarse ? 1u : sizeof(cases) / sizeof(cases[0])); ++i)
            {
                const M &k = cases[i];
                const std::vector<uint8_t> ia = wavImage(dc(2205, k.a), 22050), ib = wavImage(dc(2205, k.b), 22050);
                H3DSAMPLE ta = 0, tb = 0;
                HSAMPLE sb = 0;
                const Measure m = c.r->steady([&]() {
                    c.a->AIL_lock();
                    ta = loop3d(c, ia, k.ax, 0.0f, k.az);
                    if (k.b2d) sb = c.r->startLoop(ib, k.bv, k.bv);
                    else tb = loop3d(c, ib, k.bx, 0.0f, k.bz);
                    c.a->AIL_unlock();
                });
                end3d(c, ta);
                if (sb) c.r->endLoop(sb);
                if (tb) end3d(c, tb);
                addRow(c, "mix", k.name, m, "", false);
            }
        }

        // ---------------------------------------------------------------------------------------------- MP3 2D samples
        const AbScenarios::GameFile *findFile(const Options &o, const std::string &name)
        {
            for (size_t i = 0; i < o.mp3Files.size(); ++i) if (o.mp3Files[i].name == name && !o.mp3Files[i].bytes.empty()) return &o.mp3Files[i];
            return nullptr;
        }

        void mp3(Ctx &c)
        {
            const std::vector<std::string> names = mp3FileNames();
            Backend &b = c.r->backend();
            for (size_t i = 0; i < names.size(); ++i)
            {
                const AbScenarios::GameFile *f = findFile(*c.o, names[i]);
                if (!f) { addText(c, "mp3s", names[i], "missing"); continue; }
                b.waitFrames(b.pipelineFrames());
                b.clear();
                const HSAMPLE s = c.a->AIL_allocate_sample_handle(c.r->driver());
                c.a->AIL_init_sample(s);
                const int ok = c.a->AIL_set_named_sample_file(s, ".mp3", f->bytes.data(), static_cast<uint32_t>(f->bytes.size()), 0);
                int total = -1, current = -1;
                c.a->AIL_sample_ms_position(s, &total, &current);
                const int rate = c.a->AIL_sample_playback_rate(s);
                std::string text = "ok=" + std::to_string(ok) + " bytes=" + std::to_string(f->bytes.size()) + " rate=" + std::to_string(rate) + " ms=" + std::to_string(total) + "/"
                                   + std::to_string(current);
                c.a->AIL_set_sample_playback_rate(s, 2 * rate);
                c.a->AIL_sample_ms_position(s, &total, &current);
                text += " at2x=" + std::to_string(total);
                c.a->AIL_set_sample_playback_rate(s, rate);
                c.a->AIL_set_sample_volume_levels(s, 1.0f, 1.0f);
                c.a->AIL_set_sample_loop_count(s, 1);
                s_eos2d = 0;
                c.a->AIL_register_EOS_callback(s, &onEos2d);
                c.a->AIL_start_sample(s);
                for (int guard = 0; guard < 80000 && c.a->AIL_sample_status(s) != SMP_DONE; ++guard) b.idle();
                c.a->AIL_sample_ms_position(s, &total, &current);
                text += " done=" + std::to_string(total) + "/" + std::to_string(current) + " eos=" + std::to_string(s_eos2d.load());
                b.waitFrames(b.pipelineFrames() + 64);
                const Measure m = analyseOneShot(b.frames(0, b.frameCount()));
                c.a->AIL_register_EOS_callback(s, nullptr);
                c.a->AIL_end_sample(s);
                c.a->AIL_sample_ms_position(s, &total, &current);
                text += " end=" + std::to_string(total) + "/" + std::to_string(current);
                c.a->AIL_release_sample_handle(s);
                addRow(c, "mp3s", names[i], m, text, true);
            }
            // the answers alone (no playback) for files with other ID3v2 tag sizes: Miles' byte-based total and position
            const std::vector<std::string> totals = mp3TotalFileNames();
            for (size_t i = 0; i < totals.size(); ++i)
            {
                const AbScenarios::GameFile *f = findFile(*c.o, totals[i]);
                if (!f) { addText(c, "mp3s", "total " + totals[i], "missing"); continue; }
                const HSAMPLE s = c.a->AIL_allocate_sample_handle(c.r->driver());
                c.a->AIL_init_sample(s);
                const int ok = c.a->AIL_set_named_sample_file(s, ".mp3", f->bytes.data(), static_cast<uint32_t>(f->bytes.size()), 0);
                int total = -1, current = -1;
                c.a->AIL_sample_ms_position(s, &total, &current);
                const int rate = c.a->AIL_sample_playback_rate(s);
                c.a->AIL_release_sample_handle(s);
                addText(c, "mp3s", "total " + totals[i], "ok=" + std::to_string(ok) + " bytes=" + std::to_string(f->bytes.size()) + " rate=" + std::to_string(rate)
                        + " ms=" + std::to_string(total) + "/" + std::to_string(current));
            }
        }
    }

    bool only(Options &o, const std::string &group)
    {
        bool *flags[] = { &o.pan, &o.orient, &o.dist, &o.vol, &o.obst, &o.input, &o.occl, &o.occlen, &o.rate, &o.offset, &o.state, &o.mix, &o.mp3 };
        const char *names[] = { "pan", "orient", "dist", "vol", "obst", "input", "occl", "occlen", "rate", "offset", "state", "mix", "mp3" };
        bool known = false;
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        {
            *flags[i] = group == names[i];
            known = known || *flags[i];
        }
        return known;
    }

    std::vector<std::string> mp3FileNames()
    {
        std::vector<std::string> v;
        v.push_back("sample/ui_npe2_quest_step_complete.mp3");
        v.push_back("sample/voc_wookiee_med_2sec_01.mp3");
        v.push_back("music/amb_alarm_air_raid.mp3");
        v.push_back("music/mus_int_complete_rebel.mp3");
        return v;
    }

    std::vector<std::string> mp3TotalFileNames()
    {
        // ID3v2 tags of 2107, 2103, 138, 157 and 132372 bytes (the files above have 1024 or none); then the kinds of the game's MP3 files of at most
        // 64 KiB (the 2D cached ones): no ID3v2 tag but an ID3v1 trailer (14 files), a 256-byte (2) and a 4096-byte tag (1) with a trailer, and
        // another 1024-byte one (13 in all)
        std::vector<std::string> v;
        v.push_back("music/int_accepted_neutral.mp3");
        v.push_back("music/mus_acq_academic.mp3");
        v.push_back("music/mus_ahsoka.mp3");
        v.push_back("music/mus_jabba_flow.mp3");
        v.push_back("music/mus_lifeday_song_04.mp3");
        v.push_back("music/mus_combat_b_def.mp3");
        v.push_back("music/mus_combat_d_def.mp3");
        v.push_back("music/mus_player_v_player_c_death.mp3");
        v.push_back("music/mus_player_v_player_c_vict.mp3");
        v.push_back("sample/vo_meddroid_01.mp3");
        v.push_back("sample/ui_npe2_quest_completed.mp3");
        return v;
    }

    HPROVIDER findProvider(const MilesApi *api, const std::string &name)
    {
        HPROENUM next = 0;
        HPROVIDER provider = 0, found = 0;
        char *n = nullptr;
        while (api->AIL_enumerate_3D_providers(&next, &provider, &n))
            if (n && name == n) found = provider;
        return found;
    }

    H3DSAMPLE start3d(const MilesApi *a, HPROVIDER provider, const Voice3d &v, Miles3DSampleCallback eos)
    {
        const H3DSAMPLE t = a->AIL_allocate_3D_sample_handle(provider);
        if (t == 0) return 0;
        a->AIL_set_3D_sample_file(t, v.data ? v.data : v.image.data());
        a->AIL_set_3D_sample_volume(t, v.volume);
        a->AIL_set_3D_sample_effects_level(t, 0.0f);
        a->AIL_set_3D_sample_occlusion(t, v.occlusion);
        a->AIL_set_3D_sample_obstruction(t, v.obstruction);
        a->AIL_set_3D_sample_playback_rate(t, v.rate);
        a->AIL_set_3D_sample_loop_count(t, v.loops);
        if (eos) a->AIL_register_3D_EOS_callback(t, eos);
        a->AIL_set_3D_position(t, v.position[0], v.position[1], v.position[2]);
        a->AIL_set_3D_velocity_vector(t, 0.0f, 0.0f, 0.0f);
        a->AIL_set_3D_sample_distances(t, v.maxDistance, v.minDistance);
        a->AIL_start_3D_sample(t);
        return t;
    }

    std::vector<int16_t> alignedPeriod(const std::vector<int16_t> &pcm, int channel, size_t period, size_t lead)
    {
        const size_t frames = pcm.size() / 2;
        if (period == 0 || frames < 2 * period + lead)
            return pcm;
        size_t peak = 0;
        int best = -1;
        for (size_t f = 0; f < period; ++f)
        {
            const int v = std::abs(static_cast<int>(pcm[2 * f + static_cast<size_t>(channel)]));
            if (v > best) { best = v; peak = f; }
        }
        const size_t start = peak >= lead ? peak - lead : peak + period - lead;
        return std::vector<int16_t>(pcm.begin() + static_cast<std::ptrdiff_t>(2 * start), pcm.begin() + static_cast<std::ptrdiff_t>(2 * (start + period)));
    }

    bool run(Runner &runner, const Options &o, std::vector<Row> &rows)
    {
        const MilesApi *a = runner.backend().api();
        Ctx c;
        c.r = &runner; c.a = a; c.rows = &rows; c.o = &o;
        c.provider = findProvider(a, o.provider);
        if (c.provider == 0 || a->AIL_open_3D_provider(c.provider) != 0)
        {
            std::printf("  provider '%s' not available\n", o.provider.c_str());
            return false;
        }
        c.listener = a->AIL_open_3D_listener(c.provider);
        a->AIL_set_3D_rolloff_factor(c.provider, 0.0f);
        defaultListener(c);
        const std::vector<uint8_t> zeros = wavImage(dc(2205, 0), 22050);
        const HSAMPLE keepAlive = runner.startLoop(zeros, 1.0f, 1.0f);
        if (o.pan) { std::puts("pan:"); pan(c); }
        if (o.orient) { std::puts("orient:"); orient(c); }
        if (o.dist) { std::puts("dist:"); dist(c); }
        if (o.vol) { std::puts("vol:"); vol(c); }
        if (o.obst) { std::puts("obst:"); obst(c); }
        if (o.input) { std::puts("input:"); input(c); }
        if (o.occl) { std::puts("occl:"); occl(c); }
        if (o.occlen) { std::puts("occlen:"); occlen(c); }
        if (o.rate) { std::puts("rate:"); rate(c); }
        if (o.offset) { std::puts("offset:"); offset(c); }
        if (o.state) { std::puts("state:"); state(c); }
        if (o.mix) { std::puts("mix:"); mix(c); }
        if (o.mp3) { std::puts("mp3s:"); mp3(c); }
        runner.endLoop(keepAlive);
        a->AIL_close_3D_listener(c.listener);
        a->AIL_close_3D_provider(c.provider);
        return true;
    }
}
