// UIGBuffer.cpp -- see UIGBuffer.h.
#include "UIGBuffer.h"

#include "UICanvas.h"
#include "UIWidgetRenderHelper.h"

const char *const UIGBuffer::TypeName = "GBuffer";

UIGBuffer::UIGBuffer() : UIWidget(), m_primitives() {}

UIGBuffer::~UIGBuffer() { ClearBuffer(); }

bool UIGBuffer::IsA(const UITypeID type) const { return type == TUIGBuffer || UIWidget::IsA(type); }
const char *UIGBuffer::GetTypeName() const { return TypeName; }
UIBaseObject *UIGBuffer::Clone() const { return new UIGBuffer; }

void UIGBuffer::ClearBuffer()
{
    for (PrimitiveMap::iterator i = m_primitives.begin(); i != m_primitives.end(); ++i)
    {
        UIWidget *const widget = i->second;                               // the primitive destructor(null)
        if (widget)
        {
            widget->SetVisible(false);                                    // vtable +0xb4
            widget->Detach(nullptr);                                      // vtable +0x14
        }
    }
    m_primitives.clear();
}

void UIGBuffer::AddWidget(UIWidget *widget, float depth)
{
    if (!widget)
        return;
    widget->Attach(nullptr);                                              // vtable +0x10
    m_primitives.insert(std::make_pair(depth, widget));                   // multimap insert: after the equal keys
}

void UIGBuffer::Render(UICanvas &canvas) const
{
    // the image walks the tree from the end: the largest depth first, and for equal depths the last added first
    for (PrimitiveMap::const_reverse_iterator i = m_primitives.rbegin(); i != m_primitives.rend(); ++i)
    {
        UIWidget *const widget = i->second;                               // type 2
        widget->SetVisible(true);
        UIWidgetRenderHelper::renderWidget(canvas, *widget, 0);
        widget->SetVisible(false);
    }
}

void UIGBuffer::GetDrawOrder(std::vector<UIWidget *> &widgets) const
{
    widgets.clear();
    for (PrimitiveMap::const_reverse_iterator i = m_primitives.rbegin(); i != m_primitives.rend(); ++i)
        widgets.push_back(i->second);
}
