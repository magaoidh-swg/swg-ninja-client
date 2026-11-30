// CuiGenericRenderer.cpp -- see CuiGenericRenderer.h.
#include "CuiGenericRenderer.h"

const char *const CuiGenericRenderer::TypeName = "CuiGenericRenderer";

CuiGenericRenderer::CuiGenericRenderer() : m_callback(nullptr)
{
}

CuiGenericRenderer::~CuiGenericRenderer()
{
}

bool CuiGenericRenderer::IsA(const UITypeID type) const { return type == TUIWidget || type == TUIObject; }
const char *CuiGenericRenderer::GetTypeName() const { return TypeName; }
UIBaseObject *CuiGenericRenderer::Clone() const { return new CuiGenericRenderer; }
UIStyle *CuiGenericRenderer::GetStyle() const { return nullptr; }

void CuiGenericRenderer::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);
    if (m_callback)
        m_callback->render(*this, canvas);       // vtable slot 1
}
