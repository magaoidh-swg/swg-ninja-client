// UIWidgetRenderHelper.h -- the one draw step of a child widget that UIPage::RenderObjects repeats for every child: UIWidgetRender.cpp's file local renderWidget
// made callable for the widgets that draw a widget of their own list (UIGBuffer's widget primitives).
#ifndef SWG_CLIENT_UI_UIWIDGETRENDERHELPER_H
#define SWG_CLIENT_UI_UIWIDGETRENDERHELPER_H

class UICanvas;
class UIWidget;

namespace UIWidgetRenderHelper
{
    void renderWidget(UICanvas &canvas, UIWidget &widget, int phase);
}

#endif
