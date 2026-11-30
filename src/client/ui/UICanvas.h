// UICanvas.h -- the UI drawing surface: transform / clip / colour / opacity state stack, deformer queue and the primitive virtuals the widgets draw
// through (BltFrom, RenderLines, RenderQuad, ...). The primitive virtuals draw nothing in the base class; CuiLayer::EngineCanvas (userInterface)
// implements them over the graphics layer and a test recorder implements them over a draw-call log.
//
// Recovered object layout (x86; sizeof == 0x9c):
//   +00 UIBaseObject (0x1c)   +1c UISize mSize   +24 UIPoint mOrigin   +2c UIFloatPoint mSrcScale (1,1)   +34 mGenerator (always null: the
//   2005 canvas has no generator object, canvases are made by UICanvasFactory)
//   +38 UICanvasState mState (0x5c bytes, copied by PushState):
//        +38 UIPoint Translation  +40 float TransformationMatrix[3][3]  +64 UIRect ClippingRect  +74 UIColor Color  +78 float Opacity
//        +7c bool TranslationOnly  +7d bool EnableFiltering  +80 UIFloatPoint mShear  +88 vector<UIDeformer *> mDeformers (begin, end, cap)
//   +94 mStateStack (vector<UICanvasState> *)   +98 long mFlushCount
// Recovered vtable (indices continue after UIBaseObject's 0..28):
//   [29] Generate  [30] BeginRendering  [31] EndRendering  [32] SetSize  [33] GetSize
//   [34] GetWidth  [35] GetHeight  [36] BltFrom  [37] BltFromNoScaleOrRotate  [38] ClearTo
//   [39] RenderLines (colours)  [40] RenderLines  [41] RenderLineStrip  [42] RenderTriangles
//   [43] Flush  [44] EnableFiltering  [45] Refresh  [46] RenderQuad  [47] RenderQuad (colours)
//   [48] Reload
#ifndef SWG_CLIENT_UI_UICANVAS_H
#define SWG_CLIENT_UI_UICANVAS_H

#include "UIBaseObject.h"

#include <cstddef>
#include <vector>

struct UILine
{
    UILine() {}
    UILine(const UIFloatPoint &a, const UIFloatPoint &b) : p1(a), p2(b) {}
    UIFloatPoint p1, p2;
};

struct UITriangle
{
    UITriangle() {}
    UIFloatPoint p1, p2, p3;
};

class UICanvas;

// Deformers warp the vertices of everything drawn while they are queued on a canvas (UIDeformer.h: UIDeformerWave / Rotate / HUD). The canvas
// needs the two calls recovered from UICanvas::Deform and UICanvas::GetDeformScale.
class UIDeformer;

struct UICanvasState
{
    UICanvasState() : Opacity(1.0f), TranslationOnly(true), EnableFiltering(false)
    {
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                TransformationMatrix[r][c] = (r == c) ? 1.0f : 0.0f;
    }
    UIPoint Translation;
    float TransformationMatrix[3][3];   // [row][column]
    UIRect ClippingRect;
    UIColor Color;
    float Opacity;
    bool TranslationOnly;
    bool EnableFiltering;
    UIFloatPoint mShear;
    std::vector<UIDeformer *> mDeformers;
};

class UICanvas : public UIBaseObject
{
public:
    static const char *const TypeName;                                            // "Canvas"

    explicit UICanvas(const UISize &);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual bool Generate() const { return true; }                                // [29] (no generator object here: always true)
    virtual bool BeginRendering() { mFlushCount = 0; return true; }
    virtual void EndRendering() {}
    virtual void SetSize(const UISize &s) { mSize = s; }
    virtual void GetSize(UISize &out) const { out = mSize; }
    virtual long GetWidth() const { return mSize.x; }
    virtual long GetHeight() const { return mSize.y; }
    virtual void BltFrom(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size);
    virtual void BltFromNoScaleOrRotate(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size);
    virtual void ClearTo(const UIColor &color, const UIRect &rect);
#pragma warning(push)
#pragma warning(disable : 4100)   // the base-class primitives draw nothing
    virtual void RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UIFloatPoint *uvs, const UIColor *colors) {}
    virtual void RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UILine *uvs) {}
    virtual void RenderLineStrip(const UICanvas *src, int pointCount, const UIFloatPoint *points) {}
    virtual void RenderTriangles(const UICanvas *src, int triangleCount, const UITriangle *tris, const UITriangle *uvs) {}
    virtual void Flush() { ++mFlushCount; }
    virtual void EnableFiltering(bool b) { mState.EnableFiltering = b; }
    virtual void Refresh() {}
    virtual void RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4]) {}
    virtual void RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const UIColor colors[4]) {}
    virtual void Reload(const UINarrowString &newTextureName) {}
#pragma warning(pop)

    void RenderLine(const UILine &line);

    void PushState();
    void RestoreState();
    void RestoreClip();
    void RestoreTransform();
    void RestoreOpacity();
    void PopState();

    void Translate(const UIPoint &p) { Translate(p.x, p.y); }                     // inline in the original (call sites such as)
    void Translate(UIScalar x, UIScalar y);
    const UIPoint &GetTranslation() const { return mState.Translation; }
    void Rotate(float turns);                                                     // angle in turns: multiplied by 2*pi
    void Scale(float horizontal, float vertical);

    bool Clip(const UIRect &r) { return Clip(r.left, r.top, r.right, r.bottom); }
    bool Clip(UIScalar left, UIScalar top, UIScalar right, UIScalar bottom);
    void GetClip(UIRect &out) const;
    void SetClip(const UIRect &in);
    const UIRect &GetClipRaw() const { return mState.ClippingRect; }

    void SetColor(const UIColor &c);                                              // rgb only, alpha untouched
    const UIColor &GetColor() const { return mState.Color; }
    void ModifyColor(const UIColor &c);
    void SetOpacity(float opacity);                                               // also derives the colour alpha
    void ModifyOpacity(float factor);
    float GetOpacity() const { return mState.Opacity; }
    bool IsTransparent() const { return mState.Color.a == 0; }
    bool IsNotTransparent() const { return mState.Color.a != 0; }
    long GetFlushCount() const { return mFlushCount; }
    void SetSourceScale(float x, float y) { mSrcScale.x = x; mSrcScale.y = y; }
    const UIFloatPoint &GetSourceScale() const { return mSrcScale; }
    void SetShear(const UIFloatPoint &s) { mState.mShear = s; }
    void Shear(const UIFloatPoint &s) { mState.mShear.x += s.x; mState.mShear.y += s.y; }
    const UIFloatPoint &GetShear() const { return mState.mShear; }

    UIPoint Transform(const UIPoint &in) const { return Transform(in.x, in.y); }
    UIPoint Transform(UIScalar x, UIScalar y) const;
    UIFloatPoint TransformFP(float x, float y) const;
    void Transform(float &x, float &y) const;
    static void PerformShearing(float &x, float &y, const UIFloatPoint &shear);
    static void PerformShearing(long &x, long &y, const UIFloatPoint &shear);

    const UICanvasState &GetCurrentState() const { return mState; }
    void SetCurrentState(const UICanvasState &s) { mState = s; }

    void QueueDeformer(UIDeformer &);
    void DequeueDeformer(const UIDeformer &);
    const std::vector<UIDeformer *> &GetDeformers() const { return mState.mDeformers; }
    void Deform(const UIFloatPoint *in, UIFloatPoint *out, size_t count);
    void GetDeformScale(UIFloatPoint &out);
    bool IsDeforming() const { return !mState.mDeformers.empty(); }
    bool IsFiltering() const { return mState.EnableFiltering; }

protected:
    virtual ~UICanvas();

    UISize mSize;                   // +1c
    UIPoint mOrigin;                // +24
    UIFloatPoint mSrcScale;         // +2c
    void *mGenerator;               // +34 (always null here)
    UICanvasState mState;           // +38
    std::vector<UICanvasState> *mStateStack;   // +94
    long mFlushCount;               // +98

private:
    UICanvas(const UICanvas &);
    UICanvas &operator=(const UICanvas &);
};

#endif
