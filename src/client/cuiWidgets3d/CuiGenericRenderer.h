// CuiGenericRenderer.h -- a UI widget that draws nothing itself: it renders its background and then hands the canvas to a callback (the owner of the
// widget draws the cursor / the 3D scene / whatever it needs into the widget's rectangle).
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIGENERICRENDERER_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIGENERICRENDERER_H

#include "UIWidget.h"

class CuiGenericRenderer : public UIWidget
{
public:
    static const char *const TypeName;   // "CuiGenericRenderer"

    class Callback
    {
    public:
        virtual ~Callback() {}                                               // slot 0
        virtual void render(const UIWidget &widget, UICanvas &canvas) = 0;   // slot 1
    };

    CuiGenericRenderer();

    virtual bool IsA(const UITypeID type) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &canvas) const;

    void setCallback(Callback *callback) { m_callback = callback; }
    Callback *getCallback() const { return m_callback; }

protected:
    virtual ~CuiGenericRenderer();

private:
    CuiGenericRenderer(const CuiGenericRenderer &);
    CuiGenericRenderer &operator=(const CuiGenericRenderer &);

    Callback *m_callback;                                                    // +0x104
};

#endif
