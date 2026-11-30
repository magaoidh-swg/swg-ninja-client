// CraftWidgets.cpp -- see CraftWidgets.h.
#include "CraftWidgets.h"

#include "CuiMediator.h"
#include "Fatal.h"
#include "Ftol.h"
#include "UIBaseObject.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cstring>

bool CraftWidgets::isRunner(const UIBaseObject &object)
{
    if (object.IsA(TUIRunner))
        return true;
    const char *const typeName = object.GetTypeName();
    return typeName && std::strcmp(typeName, "Runner") == 0;
}

UIWidget *CraftWidgets::findRunner(const CuiMediator &mediator, const char *name, bool optional)
{
    UIBaseObject *const result = mediator.getCodeDataObject(mediator.getCodeData(), TUIObject, name, optional);
    if (result && isRunner(*result) && result->IsA(TUIWidget))
        return static_cast<UIWidget *>(result);
    if (!optional)
        Fatal("Unable to find CodeData object '%s' from '%s'", name, mediator.getPage().GetFullPath().c_str());
    return nullptr;
}

UIColor CraftWidgets::lerpColor(const UIColor &a, const UIColor &b, float t)
{
    const X87::Rounder r;
    const unsigned char ac[4] = { a.r, a.g, a.b, a.a };
    const unsigned char bc[4] = { b.r, b.g, b.b, b.a };
    unsigned char out[4];
    for (int i = 0; i < 4; ++i)
    {
        // fild a; fild b; fsub (exact integers), fmul t, faddp a, fst (the stored float is what the clamp compares against and reads back)
        const double difference = static_cast<double>(bc[i]) - static_cast<double>(ac[i]);
        const double value = r(static_cast<double>(ac[i]) + r(difference * static_cast<double>(t)));
        const float stored = static_cast<float>(value);
        // std::min(value, 255.0f) then std::max(0.0f, ...): fcomp against the constant 255.0f picks it unless the value is below it (an unordered value
        // picks it too), fcomp against 0.0f picks the zero unless it is below the selected value
        float selected = stored;
        if (!(value < 255.0))
            selected = 255.0f;
        if (!(0.0f < selected))
            selected = 0.0f;
        out[i] = static_cast<unsigned char>(SharedMath::ftolLow32(static_cast<double>(selected)));
    }
    return UIColor(out[0], out[1], out[2], out[3]);
}
