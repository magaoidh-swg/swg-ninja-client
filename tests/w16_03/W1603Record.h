// W1603Record.h -- TEST-ONLY draw recording for the unit test: a structured record of every drawing primitive of a canvas
// (text part compared exactly, float part with a tolerance) and the recording canvas.
#ifndef SWG_TESTS_W16_03_W1603RECORD_H
#define SWG_TESTS_W16_03_W1603RECORD_H

#include "RecordingCanvas.h"

#include "UICanvas.h"
#include "UILoader.h"
#include "UIManager.h"
#include "UIString.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace W16
{
    typedef std::function<bool(const std::string &name, std::string &content)> FileProvider;

    // ------------------------------------------------------------------------------------------------------------------------------ draw records
    struct Rec
    {
        std::string text;
        std::vector<float> f;
    };
    typedef std::vector<Rec> RecLog;

    inline std::string hexColors(const unsigned char *c, int count)
    {
        std::string s;
        char b[16];
        for (int i = 0; i < count; ++i)
        {
            std::snprintf(b, sizeof(b), "%02x%02x%02x%02x,", c[4 * i], c[4 * i + 1], c[4 * i + 2], c[4 * i + 3]);
            s += b;
        }
        return s;
    }

    inline float closeEnough(float a, float b)
    {
        if (std::isnan(a) || std::isnan(b))
            return std::isnan(a) && std::isnan(b) ? 0.0f : 1e9f;
        return std::fabs(a - b);
    }

    // the first difference of two logs, or an empty string
    inline size_t &firstDifference()
    {
        static size_t i = 0;
        return i;
    }

    inline std::string compareLogs(const RecLog &orig, const RecLog &mine, float tolerance)
    {
        const size_t n = orig.size() < mine.size() ? orig.size() : mine.size();
        firstDifference() = n;
        for (size_t i = 0; i < n; ++i)
        {
            firstDifference() = i;
            if (orig[i].text != mine[i].text)
                return "record " + std::to_string(i) + " text\n  original:       " + orig[i].text + "\n  reconstruction: " + mine[i].text;
            if (orig[i].f.size() != mine[i].f.size())
                return "record " + std::to_string(i) + " float count " + orig[i].text;
            for (size_t k = 0; k < orig[i].f.size(); ++k)
            {
                const float a = orig[i].f[k], b = mine[i].f[k];
                if (closeEnough(a, b) > tolerance + 1e-5f * std::fabs(a))
                {
                    char d[200];
                    std::snprintf(d, sizeof(d), "record %zu float %zu: original %.9g reconstruction %.9g (%s)", i, k, a, b, orig[i].text.substr(0, 60).c_str());
                    return d;
                }
            }
        }
        if (orig.size() != mine.size())
            return "record counts differ: " + std::to_string(orig.size()) + " vs " + std::to_string(mine.size());
        return std::string();
    }

    // ------------------------------------------------------------------------------------------------------------------------------ the recording canvas
    class Recorder : public RecordingCanvas
    {
    public:
        explicit Recorder(const UISize &size) : RecordingCanvas(size) {}
        RecLog log;

        void push(const std::string &text, const float *f = nullptr, size_t count = 0)
        {
            Rec r;
            r.text = text;
            if (f)
                r.f.assign(f, f + count);
            log.push_back(r);
        }
        virtual void BltFrom(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
        {
            push(formatBlt("BLT", name(src), source.x, source.y, destination.x, destination.y, size.x, size.y, snapshot()));
        }
        virtual void BltFromNoScaleOrRotate(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
        {
            push(formatBlt("BLTN", name(src), source.x, source.y, destination.x, destination.y, size.x, size.y, snapshot()));
        }
        virtual void ClearTo(const UIColor &color, const UIRect &rect)
        {
            const unsigned char c[4] = { color.r, color.g, color.b, color.a };
            const int r[4] = { rect.left, rect.top, rect.right, rect.bottom };
            push(formatClear(c, r, snapshot()));
        }
        virtual void Flush()
        {
            UICanvas::Flush();
            push("FLUSH");
        }
        virtual void RenderQuad(const UICanvas *src, const UIFloatPoint v[4], const UIFloatPoint uv[4])
        {
            float f[16];
            for (int i = 0; i < 4; ++i)
            {
                f[2 * i] = v[i].x;
                f[2 * i + 1] = v[i].y;
                f[8 + 2 * i] = uv[i].x;
                f[8 + 2 * i + 1] = uv[i].y;
            }
            push("QUAD " + name(src) + " " + formatState(snapshot()), f, 16);
        }
        virtual void RenderQuad(const UICanvas *src, const UIFloatPoint v[4], const UIFloatPoint uv[4], const UIColor c[4])
        {
            float f[16];
            unsigned char bytes[16];
            for (int i = 0; i < 4; ++i)
            {
                f[2 * i] = v[i].x;
                f[2 * i + 1] = v[i].y;
                f[8 + 2 * i] = uv[i].x;
                f[8 + 2 * i + 1] = uv[i].y;
                bytes[4 * i] = c[i].r;
                bytes[4 * i + 1] = c[i].g;
                bytes[4 * i + 2] = c[i].b;
                bytes[4 * i + 3] = c[i].a;
            }
            push("QUADC " + name(src) + " " + hexColors(bytes, 4) + " " + formatState(snapshot()), f, 16);
        }
        virtual void RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UIFloatPoint *uvs, const UIColor *colors)
        {
            std::vector<float> f;
            for (int i = 0; i < numLines; ++i)
            {
                f.push_back(lines[i].p1.x);
                f.push_back(lines[i].p1.y);
                f.push_back(lines[i].p2.x);
                f.push_back(lines[i].p2.y);
            }
            if (uvs)
            {
                const UILine *uv = reinterpret_cast<const UILine *>(uvs);
                for (int i = 0; i < numLines; ++i)
                {
                    f.push_back(uv[i].p1.x);
                    f.push_back(uv[i].p1.y);
                    f.push_back(uv[i].p2.x);
                    f.push_back(uv[i].p2.y);
                }
            }
            std::vector<unsigned char> bytes;
            if (colors)
                for (int i = 0; i < 2 * numLines; ++i)
                {
                    bytes.push_back(colors[i].r);
                    bytes.push_back(colors[i].g);
                    bytes.push_back(colors[i].b);
                    bytes.push_back(colors[i].a);
                }
            push("LINESC " + name(src) + " n=" + std::to_string(numLines) + (uvs ? " uv " : " nouv ") + (colors ? hexColors(bytes.data(), 2 * numLines) : std::string("nocolors")) + " " +
                     formatState(snapshot()),
                 f.data(), f.size());
        }
    };

    class ReconFactory : public UICanvasFactory
    {
    public:
        virtual UICanvas *createCanvas(const UINarrowString &, const UINarrowString &) { return new RecordingCanvas(UISize(512, 512)); }
    };

    // ------------------------------------------------------------------------------------------------------------------------------ loaders
    class MemoryLoader : public UILoader
    {
    public:
        FileProvider provider;
        virtual bool LoadStringFromResource(const UINarrowString &name, UINarrowString &out)
        {
            std::string content;
            if (!provider || !provider(name, content))
                return false;
            out = content.c_str();
            return true;
        }
    };

}

#endif
