// RecordingCanvas.h -- TEST-ONLY. A UICanvas that draws nothing and logs every drawing primitive together with the complete canvas state it was called
// under (translation, transformation matrix, clip, colour, opacity, source scale, filtering, shear). Two runs that draw the same page produce the same log
// exactly when every widget, style and font routine issued the same primitives in the same state.
#ifndef SWG_TESTS_UI_RECORDINGCANVAS_H
#define SWG_TESTS_UI_RECORDINGCANVAS_H

#include "UICanvas.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct CanvasSnapshot
{
    int translation[2];
    float matrix[9];
    int clip[4];
    unsigned char color[4];
    float opacity;
    float sourceScale[2];
    bool filtering, translationOnly;
    float shear[2];
    size_t deformers;
};

inline std::string hexFloat(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    char b[16];
    std::snprintf(b, sizeof(b), "%08x", bits);
    return b;
}

inline std::string formatState(const CanvasSnapshot &s)
{
    char b[512];
    std::snprintf(b, sizeof(b), "tr=%d,%d clip=%d,%d,%d,%d col=%02x%02x%02x%02x op=%s ss=%s,%s filt=%d to=%d sh=%s,%s def=%zu mat=", s.translation[0],
                  s.translation[1], s.clip[0], s.clip[1], s.clip[2], s.clip[3], s.color[0], s.color[1], s.color[2], s.color[3], hexFloat(s.opacity).c_str(),
                  hexFloat(s.sourceScale[0]).c_str(), hexFloat(s.sourceScale[1]).c_str(), s.filtering ? 1 : 0, s.translationOnly ? 1 : 0,
                  hexFloat(s.shear[0]).c_str(), hexFloat(s.shear[1]).c_str(), s.deformers);
    std::string out = b;
    for (int i = 0; i < 9; ++i)
        out += hexFloat(s.matrix[i]) + (i == 8 ? "" : ",");
    return out;
}

inline std::string formatBlt(const char *kind, const std::string &src, int sx, int sy, int dx, int dy, int w, int h, const CanvasSnapshot &s)
{
    char b[200];
    std::snprintf(b, sizeof(b), "%s %s s=%d,%d d=%d,%d z=%d,%d ", kind, src.c_str(), sx, sy, dx, dy, w, h);
    return b + formatState(s);
}

inline std::string formatClear(const unsigned char c[4], const int r[4], const CanvasSnapshot &s)
{
    char b[200];
    std::snprintf(b, sizeof(b), "CLEAR %02x%02x%02x%02x r=%d,%d,%d,%d ", c[0], c[1], c[2], c[3], r[0], r[1], r[2], r[3]);
    return b + formatState(s);
}

inline std::string formatQuad(const std::string &src, const float v[8], const float uv[8], const CanvasSnapshot &s)
{
    std::string out = "QUAD " + src;
    for (int i = 0; i < 4; ++i)
        out += " " + hexFloat(v[2 * i]) + "," + hexFloat(v[2 * i + 1]) + "/" + hexFloat(uv[2 * i]) + "," + hexFloat(uv[2 * i + 1]);
    return out + " " + formatState(s);
}

class RecordingCanvas : public UICanvas
{
public:
    explicit RecordingCanvas(const UISize &size) : UICanvas(size) {}
    virtual ~RecordingCanvas() {}
    virtual UIBaseObject *Clone() const { return nullptr; }

    std::vector<std::string> records;

    CanvasSnapshot snapshot() const
    {
        const UICanvasState &s = GetCurrentState();
        CanvasSnapshot r;
        r.translation[0] = s.Translation.x;
        r.translation[1] = s.Translation.y;
        for (int i = 0; i < 9; ++i)
            r.matrix[i] = s.TransformationMatrix[i / 3][i % 3];
        r.clip[0] = s.ClippingRect.left;
        r.clip[1] = s.ClippingRect.top;
        r.clip[2] = s.ClippingRect.right;
        r.clip[3] = s.ClippingRect.bottom;
        r.color[0] = s.Color.r;
        r.color[1] = s.Color.g;
        r.color[2] = s.Color.b;
        r.color[3] = s.Color.a;
        r.opacity = s.Opacity;
        r.sourceScale[0] = GetSourceScale().x;
        r.sourceScale[1] = GetSourceScale().y;
        r.filtering = s.EnableFiltering;
        r.translationOnly = s.TranslationOnly;
        r.shear[0] = s.mShear.x;
        r.shear[1] = s.mShear.y;
        r.deformers = s.mDeformers.size();
        return r;
    }

    static std::string name(const UICanvas *c) { return c ? c->GetName() : std::string("-"); }

    virtual void BltFrom(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
    {
        records.push_back(formatBlt("BLT", name(src), source.x, source.y, destination.x, destination.y, size.x, size.y, snapshot()));
    }
    virtual void BltFromNoScaleOrRotate(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
    {
        records.push_back(formatBlt("BLTN", name(src), source.x, source.y, destination.x, destination.y, size.x, size.y, snapshot()));
    }
    virtual void ClearTo(const UIColor &color, const UIRect &rect)
    {
        const unsigned char c[4] = { color.r, color.g, color.b, color.a };
        const int r[4] = { rect.left, rect.top, rect.right, rect.bottom };
        records.push_back(formatClear(c, r, snapshot()));
    }
    virtual void Flush() { UICanvas::Flush(); records.push_back("FLUSH"); }
    virtual void RenderQuad(const UICanvas *src, const UIFloatPoint v[4], const UIFloatPoint uv[4])
    {
        float vv[8], uu[8];
        for (int i = 0; i < 4; ++i)
        {
            vv[2 * i] = v[i].x;
            vv[2 * i + 1] = v[i].y;
            uu[2 * i] = uv[i].x;
            uu[2 * i + 1] = uv[i].y;
        }
        records.push_back(formatQuad(name(src), vv, uu, snapshot()));
    }
    virtual void RenderQuad(const UICanvas *src, const UIFloatPoint v[4], const UIFloatPoint uv[4], const UIColor c[4])
    {
        (void)c;
        RenderQuad(src, v, uv);
    }
};

// Records only the quads: BltFrom / BltFromNoScaleOrRotate / ClearTo run the real UICanvas code, so the primitive bodies themselves are recorded.
class QuadRecordingCanvas : public RecordingCanvas
{
public:
    explicit QuadRecordingCanvas(const UISize &size) : RecordingCanvas(size) {}
    virtual void BltFrom(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
    {
        UICanvas::BltFrom(src, source, destination, size);
    }
    virtual void BltFromNoScaleOrRotate(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
    {
        UICanvas::BltFromNoScaleOrRotate(src, source, destination, size);
    }
    virtual void ClearTo(const UIColor &color, const UIRect &rect) { UICanvas::ClearTo(color, rect); }
};

#endif
