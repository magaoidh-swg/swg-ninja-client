// UICanvas.cpp -- see UICanvas.h.
#include "UICanvas.h"

#include "UIDeformer.h"

#include "UIUtils.h"

#include <cmath>
#include <cstring>

const char *const UICanvas::TypeName = "Canvas";

namespace
{
    // the two static quads BltFrom / BltFromNoScaleOrRotate fill and hand to RenderQuad: UVs, vertices
    UIFloatPoint s_theUVs[4];
    UIFloatPoint s_theVertices[4];

    inline long ftol(double v) { return static_cast<long>(UIFtol(v)); }
}

UICanvas::UICanvas(const UISize &size) : UIBaseObject(), mSize(size), mOrigin(0, 0), mSrcScale(1.0f, 1.0f), mGenerator(nullptr), mStateStack(nullptr), mFlushCount(0)
{
    mState.Translation = UIPoint(0, 0);
    mState.ClippingRect = UIRect(-2147483, -2147483, 2147483, 2147483);   // 0xffdf3b65 / 0x20c49b
    mState.Color.Set(255, 255, 255, 255);
    mState.Opacity = 1.0f;
    mState.TranslationOnly = true;
    mState.EnableFiltering = false;
    mState.mShear = UIFloatPoint(0.0f, 0.0f);
}

UICanvas::~UICanvas()
{
    mGenerator = nullptr;
    delete mStateStack;
    mStateStack = nullptr;
}

bool UICanvas::IsA(const UITypeID type) const { return type == TUICanvas || UIBaseObject::IsA(type); }
const char *UICanvas::GetTypeName() const { return TypeName; }

void UICanvas::BltFrom(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
{
    const UIPoint mapped(destination.x + mState.Translation.x, destination.y + mState.Translation.y);
    UIRect dest(mapped.x, mapped.y, mapped.x + size.x, mapped.y + size.y);

    if (mState.TranslationOnly)
    {
        if (!UIUtils::ClipRect(dest, mState.ClippingRect.left, mState.ClippingRect.top, mState.ClippingRect.right, mState.ClippingRect.bottom))
            return;
    }

    UIRect sourceRect;
    sourceRect.top = source.y + ftol(static_cast<float>(dest.top - mapped.y) * mSrcScale.y);
    sourceRect.left = source.x + ftol(static_cast<float>(dest.left - mapped.x) * mSrcScale.x);
    sourceRect.bottom = sourceRect.top + dest.Height();
    sourceRect.right = sourceRect.left + dest.Width();

    // vertices are the clipped destination rectangle without the translation, run through the canvas transform (offsets so texel centres land
    // on pixel centres are applied by the engine canvas, not here)
    dest -= mState.Translation;
    s_theVertices[0] = TransformFP(static_cast<float>(dest.left), static_cast<float>(dest.top));
    s_theVertices[1] = TransformFP(static_cast<float>(dest.right), static_cast<float>(dest.top));
    s_theVertices[2] = TransformFP(static_cast<float>(dest.left), static_cast<float>(dest.bottom));
    s_theVertices[3] = TransformFP(static_cast<float>(dest.right), static_cast<float>(dest.bottom));

    if (src)
    {
        const float invW = 1.0f / static_cast<float>(src->GetWidth());
        const float invH = 1.0f / static_cast<float>(src->GetHeight());
        const float minX = static_cast<float>(sourceRect.left), minY = static_cast<float>(sourceRect.top);
        const float maxX = static_cast<float>(sourceRect.right), maxY = static_cast<float>(sourceRect.bottom);

        s_theUVs[0].x = minX * invW;
        s_theUVs[0].y = minY * invH;
        s_theUVs[1].x = ((maxX - minX) * mSrcScale.x + minX) * invW;
        s_theUVs[1].y = s_theUVs[0].y;
        s_theUVs[2].x = s_theUVs[0].x;
        s_theUVs[2].y = ((maxY - minY) * mSrcScale.y + minY) * invH;
        s_theUVs[3].x = s_theUVs[1].x;
        s_theUVs[3].y = s_theUVs[2].y;
    }

    RenderQuad(src, s_theVertices, s_theUVs);
}

void UICanvas::BltFromNoScaleOrRotate(const UICanvas *src, const UIPoint &source, const UIPoint &destination, const UISize &size)
{
    UIPoint clippedSource(source);
    const UIPoint mapped(destination.x + mState.Translation.x, destination.y + mState.Translation.y);
    UIRect dest(mapped.x, mapped.y, mapped.x + size.x, mapped.y + size.y);

    if (mState.TranslationOnly)
    {
        const UIRect old(dest);
        const UIRect &c = mState.ClippingRect;
        // the original tests the destination against the clip rectangle by hand: same predicate as UIUtils::ClipRect
        if (dest.bottom <= c.top || dest.right <= c.left || dest.top >= c.bottom || dest.left >= c.right)
            return;
        if (dest.top < c.top) dest.top = c.top;
        if (dest.left < c.left) dest.left = c.left;
        if (dest.bottom > c.bottom) dest.bottom = c.bottom;
        if (dest.right > c.right) dest.right = c.right;
        if (dest.left > old.left)
            clippedSource.x += ftol(static_cast<float>(dest.left - old.left) * mSrcScale.x);
        if (dest.top > old.top)
            clippedSource.y += ftol(static_cast<float>(dest.top - old.top) * mSrcScale.y);
    }

    s_theVertices[0].x = static_cast<float>(dest.left);
    s_theVertices[0].y = static_cast<float>(dest.top);
    s_theVertices[1].x = static_cast<float>(dest.right);
    s_theVertices[1].y = s_theVertices[0].y;
    s_theVertices[2].x = s_theVertices[0].x;
    s_theVertices[2].y = static_cast<float>(dest.bottom);
    s_theVertices[3].x = s_theVertices[1].x;
    s_theVertices[3].y = s_theVertices[2].y;

    if (src)
    {
        const float invW = 1.0f / static_cast<float>(src->GetWidth());
        const float invH = 1.0f / static_cast<float>(src->GetHeight());
        const int right = clippedSource.x - dest.left + dest.right;     // source x + destination width
        const int bottom = clippedSource.y - dest.top + dest.bottom;
        s_theUVs[0].x = static_cast<float>(clippedSource.x) * invW;
        s_theUVs[0].y = static_cast<float>(clippedSource.y) * invH;
        s_theUVs[1].x = static_cast<float>(right) * invW;
        s_theUVs[1].y = s_theUVs[0].y;
        s_theUVs[2].x = s_theUVs[0].x;
        s_theUVs[2].y = static_cast<float>(bottom) * invH;
        s_theUVs[3].x = s_theUVs[1].x;
        s_theUVs[3].y = s_theUVs[2].y;
    }

    RenderQuad(src, s_theVertices, s_theUVs);
}

void UICanvas::ClearTo(const UIColor &color, const UIRect &rect)
{
    const UIColor old = mState.Color;
    mState.Color = color;
    BltFrom(nullptr, UIPoint(0, 0), UIPoint(rect.left, rect.top), UISize(rect.right - rect.left, rect.bottom - rect.top));
    mState.Color = old;
}

void UICanvas::RenderLine(const UILine &line)
{
    if (IsDeforming())
    {
        UIFloatPoint scale;
        GetDeformScale(scale);
        if (scale.x != UIFloatPoint::one.x || scale.y != UIFloatPoint::one.y)
            return;   // lines are not drawn while deforming
    }
    RenderLines(nullptr, 1, &line, static_cast<const UILine *>(nullptr));
}

void UICanvas::PushState()
{
    if (!mStateStack)
        mStateStack = new std::vector<UICanvasState>;
    mStateStack->push_back(mState);
}

void UICanvas::RestoreState()
{
    const UICanvasState &top = mStateStack->back();
    if (mState.EnableFiltering != top.EnableFiltering)
        EnableFiltering(top.EnableFiltering);
    mState = top;
}

void UICanvas::RestoreClip() { mState.ClippingRect = mStateStack->back().ClippingRect; }

void UICanvas::RestoreTransform()
{
    const UICanvasState &top = mStateStack->back();
    mState.Translation = top.Translation;
    std::memcpy(mState.TransformationMatrix, top.TransformationMatrix, sizeof(mState.TransformationMatrix));
}

void UICanvas::RestoreOpacity() { SetOpacity(mStateStack->back().Opacity); }

void UICanvas::PopState()
{
    const UICanvasState &top = mStateStack->back();
    if (mState.EnableFiltering != top.EnableFiltering)
        EnableFiltering(top.EnableFiltering);
    mState = top;
    mStateStack->pop_back();
}

// the translation helper the widgets inline: the offset is sheared with truncating integer arithmetic, added to the integer translation
// and folded into the matrix with the float expression (x*m0 + y*m1) + m2
void UICanvas::Translate(UIScalar x, UIScalar y)
{
    const long nx = ftol(static_cast<double>(static_cast<float>(y)) * mState.mShear.x) + x;   // fild y; fmul shear.x; _ftol
    const long ny = ftol(static_cast<double>(static_cast<float>(x)) * mState.mShear.y) + y;
    const float fx = static_cast<float>(nx), fy = static_cast<float>(ny);
    mState.Translation.x += nx;
    mState.Translation.y += ny;
    float (&m)[3][3] = mState.TransformationMatrix;
    m[0][2] = fx * m[0][0] + fy * m[0][1] + m[0][2];
    m[1][2] = fx * m[1][0] + fy * m[1][1] + m[1][2];
    m[2][2] = fx * m[2][0] + fy * m[2][1] + m[2][2];
}

void UICanvas::Scale(float horizontal, float vertical)
{
    mState.TransformationMatrix[0][0] *= horizontal;
    mState.TransformationMatrix[0][1] *= horizontal;
    mState.TransformationMatrix[1][0] *= vertical;
    mState.TransformationMatrix[1][1] *= vertical;
    mState.TranslationOnly = false;
}

// turns -> radians with the float constant 6.2831855f (0x40c90fdb); fsin/fcos evaluate in extended precision
void UICanvas::Rotate(float turns)
{
    // x87 with a 24-bit precision control: sin / cos stay in extended precision, every product and every sum is rounded to a single precision value
    const double angle = static_cast<double>(static_cast<float>(static_cast<double>(turns) * 6.2831854820251465));
    const double s = std::sin(angle), c = std::cos(angle);
    float (&m)[3][3] = mState.TransformationMatrix;
    mState.TranslationOnly = false;
    const float a = m[0][0], b = m[0][1], d = m[1][0], e = m[1][1], g = m[2][0], h = m[2][1];
    const auto product = [](float x, double y) { return static_cast<float>(static_cast<double>(x) * y); };
    m[0][0] = product(a, c) + product(b, s);
    m[0][1] = product(b, c) - product(a, s);
    m[1][0] = product(d, c) + product(e, s);
    m[1][1] = product(e, c) - product(d, s);
    m[2][0] = product(g, c) + product(h, s);
    m[2][1] = product(h, c) - product(g, s);
}

bool UICanvas::Clip(UIScalar left, UIScalar top, UIScalar right, UIScalar bottom)
{
    return UIUtils::ClipRect(mState.ClippingRect, left + mState.Translation.x, top + mState.Translation.y, right + mState.Translation.x,
                             bottom + mState.Translation.y);
}

void UICanvas::GetClip(UIRect &out) const
{
    out.left = mState.ClippingRect.left - mState.Translation.x;
    out.top = mState.ClippingRect.top - mState.Translation.y;
    out.right = mState.ClippingRect.right - mState.Translation.x;
    out.bottom = mState.ClippingRect.bottom - mState.Translation.y;
}

void UICanvas::SetClip(const UIRect &in)
{
    mState.ClippingRect.left = in.left + mState.Translation.x;
    mState.ClippingRect.top = in.top + mState.Translation.y;
    mState.ClippingRect.right = in.right + mState.Translation.x;
    mState.ClippingRect.bottom = in.bottom + mState.Translation.y;
}

void UICanvas::SetColor(const UIColor &c)
{
    mState.Color.r = c.r;
    mState.Color.g = c.g;
    mState.Color.b = c.b;
}

void UICanvas::ModifyColor(const UIColor &c)
{
    const float oo255 = 1.0f / 255.0f;
    mState.Color.r = static_cast<unsigned char>(static_cast<float>(mState.Color.r) * static_cast<float>(c.r) * oo255);
    mState.Color.g = static_cast<unsigned char>(static_cast<float>(mState.Color.g) * static_cast<float>(c.g) * oo255);
    mState.Color.b = static_cast<unsigned char>(static_cast<float>(mState.Color.b) * static_cast<float>(c.b) * oo255);
}

// the alpha derivation shared by every opacity change: >= 1 -> 255, <= 0 -> 0, otherwise _ftol(opacity * 255)
void UICanvas::SetOpacity(float opacity)
{
    mState.Opacity = opacity;
    if (opacity >= 1.0f)
        mState.Color.a = 0xff;
    else if (opacity <= 0.0f)
        mState.Color.a = 0;
    else
        mState.Color.a = static_cast<unsigned char>(ftol(static_cast<double>(opacity) * 255.0));
}

void UICanvas::ModifyOpacity(float factor) { SetOpacity(mState.Opacity * factor); }

void UICanvas::PerformShearing(float &x, float &y, const UIFloatPoint &shear)
{
    const float ox = x, oy = y;
    x = oy * shear.x + ox;
    y = ox * shear.y + oy;
}

void UICanvas::PerformShearing(long &x, long &y, const UIFloatPoint &shear)
{
    const long ox = x, oy = y;
    x = ox + ftol(static_cast<double>(static_cast<float>(oy)) * shear.x);
    y = oy + ftol(static_cast<double>(static_cast<float>(ox)) * shear.y);
}

void UICanvas::Transform(float &x, float &y) const
{
    const float sx = y * mState.mShear.x + x;
    const float sy = x * mState.mShear.y + y;
    const float (&m)[3][3] = mState.TransformationMatrix;
    x = sx * m[0][0] + sy * m[0][1] + m[0][2];
    y = sx * m[1][0] + sy * m[1][1] + m[1][2];
}

UIFloatPoint UICanvas::TransformFP(float x, float y) const
{
    UIFloatPoint p(x, y);
    Transform(p.x, p.y);
    return p;
}

UIPoint UICanvas::Transform(UIScalar x, UIScalar y) const
{
    float fx = static_cast<float>(x), fy = static_cast<float>(y);
    Transform(fx, fy);
    return UIPoint(ftol(fx), ftol(fy));
}

// the original also registers a watcher with the deformer so a destroyed deformer leaves the queue (its pointer is cleared); the queue
// holds the raw pointers here (a deformer outlives the draw of its target widget, which queues and dequeues it within one Render).
void UICanvas::QueueDeformer(UIDeformer &deformer) { mState.mDeformers.push_back(&deformer); }

void UICanvas::DequeueDeformer(const UIDeformer &) { mState.mDeformers.pop_back(); }

void UICanvas::Deform(const UIFloatPoint *in, UIFloatPoint *out, size_t count)
{
    const UIFloatPoint *source = in;
    for (size_t i = 0; i < mState.mDeformers.size(); ++i)
        if (mState.mDeformers[i] && mState.mDeformers[i]->Deform(*this, source, out, count))
            source = out;
}

void UICanvas::GetDeformScale(UIFloatPoint &out)
{
    out = UIFloatPoint::one;
    for (size_t i = 0; i < mState.mDeformers.size(); ++i)
        if (mState.mDeformers[i])
        {
            const UIFloatPoint s = mState.mDeformers[i]->GetDeformedScale();
            out.x *= s.x;
            out.y *= s.y;
        }
}
