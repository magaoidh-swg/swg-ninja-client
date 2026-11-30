// CuiWorkspaceGlassPane.h -- the transparent widget the workspace draws the iconify animation rectangles on.
#ifndef SWG_CLIENT_HUD_CUIWORKSPACEGLASSPANE_H
#define SWG_CLIENT_HUD_CUIWORKSPACEGLASSPANE_H

#include "UICanvas.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <vector>

class CuiWorkspaceGlassPane : public UIWidget
{
public:
    explicit CuiWorkspaceGlassPane(UIPage &page);

    virtual bool IsA(const UITypeID type) const { return type == TUIWidget || type == TUIObject; }
    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const;

    void pushRect(const UIRect &rect) { m_rects.push_back(rect); }
    const std::vector<UIRect> &getRects() const { return m_rects; }

    static const UIColor FillColor;                                                   // {50, 0, 20, 100} (statics)

protected:
    virtual ~CuiWorkspaceGlassPane() {}

private:
    CuiWorkspaceGlassPane(const CuiWorkspaceGlassPane &);
    CuiWorkspaceGlassPane &operator=(const CuiWorkspaceGlassPane &);

    mutable std::vector<UIRect> m_rects;                                              // +0x104
};

#endif
