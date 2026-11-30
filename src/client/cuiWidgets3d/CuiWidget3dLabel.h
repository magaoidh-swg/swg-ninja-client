// CuiWidget3dLabel.h -- the small text label CuiWidget3dObjectListViewer draws over its rectangle (the name of the object under the camera, the top and bottom captions).
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DLABEL_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DLABEL_H

#include "UIString.h"
#include "UITypes.h"

class UICanvas;
class UIBaseObject;
class UITextStyle;

class CuiWidget3dLabel
{
public:
    CuiWidget3dLabel();
    ~CuiWidget3dLabel();

    void setStyle(UITextStyle *style);
    void setText(const UIString &text, const UIColor &color);
    void setFading(bool fading);
    void update(float time);
    void render(const UISize &widgetSize, UICanvas &canvas, int index) const;

    const UIString &getText() const { return m_text; }
    UITextStyle *getStyle() const { return m_style; }
    int getTextWidth() const { return m_width; }
    const UIColor &getColor() const { return m_color; }
    float getOpacity() const { return m_opacity; }
    bool isFading() const { return m_fading; }

private:
    CuiWidget3dLabel(const CuiWidget3dLabel &);
    CuiWidget3dLabel &operator=(const CuiWidget3dLabel &);

    void recompute();

    UIString m_text;            // +0
    UITextStyle *m_style;       // +0xc
    int m_width;                // +0x10
    UIColor m_color;            // +0x14
    float m_opacity;            // +0x18
    bool m_fading;              // +0x1c
};

#endif
