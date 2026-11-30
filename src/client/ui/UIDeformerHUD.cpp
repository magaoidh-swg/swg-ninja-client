// UIDeformerHUD.cpp -- see UIDeformerHUD.h.
#include "UIDeformerHUD.h"

#include "UICanvas.h"
#include "UIUtils.h"

#include <cmath>
#include <cstdint>
#include <cstring>

const char *const UIDeformerHUD::TypeName = "DeformerHUD";

const UILowerString UIDeformerHUD::PropertyName::WarpScale("WarpScale");
const UILowerString UIDeformerHUD::PropertyName::WarpShift("WarpShift");

namespace
{
    // the square root approximation of the original (halve the exponent bits): bits = (bits >> 1) + (0x3f800000 >> 1)
    float fastSqrt(float value)
    {
        int32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        bits = (bits >> 1) + 0x1fc00000;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
}

UIDeformerHUD::UIDeformerHUD() : mWarpScale(10.0f), mWarpShift(0.0f) {}

UIDeformerHUD::~UIDeformerHUD() {}

bool UIDeformerHUD::IsA(const UITypeID type) const { return type == TUIDeformerHUD || UIDeformer::IsA(type); }
const char *UIDeformerHUD::GetTypeName() const { return TypeName; }
UIBaseObject *UIDeformerHUD::Clone() const { return new UIDeformerHUD; }

void UIDeformerHUD::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIDeformer::GetPropertyNames(in, forCopy);
    in.push_back(PropertyName::WarpScale);
    in.push_back(PropertyName::WarpShift);
}

// the shift is stored as its absolute value
bool UIDeformerHUD::SetProperty(const UILowerString &name, const UIString &value)
{
    float f = 0.0f;
    if (name == PropertyName::WarpScale)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mWarpScale = f;
        return true;
    }
    if (name == PropertyName::WarpShift)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mWarpShift = std::fabs(f);
        return true;
    }
    return UIDeformer::SetProperty(name, value);
}

bool UIDeformerHUD::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::WarpScale)
        return UIUtils::FormatFloat(value, mWarpScale);
    if (name == PropertyName::WarpShift)
        return UIUtils::FormatFloat(value, mWarpShift);
    return UIDeformer::GetProperty(name, value);
}

// always reports true; the output is written only when the canvas is wider than 8 pixels
bool UIDeformerHUD::Deform(UICanvas &canvas, const UIFloatPoint *points, UIFloatPoint *out, size_t count)
{
    UISize canvasSize(0, 0);
    canvas.GetSize(canvasSize);
    const float canvasWidth = static_cast<float>(canvasSize.x);
    const float halfWidth = canvasWidth * 0.5f;
    if (halfWidth > 4.0f)
    {
        const float ooWidth = 1.0f / canvasWidth;
        for (size_t i = 0; i < count; ++i, ++points, ++out)
        {
            const float xoffset = (points->x - halfWidth) * ooWidth;
            const float offset = fastSqrt(xoffset * xoffset + mWarpShift);
            out->x = points->x;
            out->y = offset * mWarpScale + points->y;
        }
    }
    return true;
}
