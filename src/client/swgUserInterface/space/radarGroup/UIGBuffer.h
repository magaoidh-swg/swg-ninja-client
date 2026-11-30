// UIGBuffer.h -- the depth sorted draw list widget the planar space radar draws its blips with: widgets are added with a depth (AddWidget) and drawn back to front (the
// largest depth first) when the buffer is drawn; ClearBuffer empties the list.  The widgets are not copied: the buffer holds each one (Attach) and shows it just for its draw.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_UIGBUFFER_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_UIGBUFFER_H

#include "UIWidget.h"

#include <map>
#include <vector>

class UIGBuffer : public UIWidget
{
public:
    static const char *const TypeName;                          // "GBuffer"

    UIGBuffer();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &) const;

    void ClearBuffer();
    void AddWidget(UIWidget *widget, float depth);              // a null widget adds nothing
    size_t GetPrimitiveCount() const { return m_primitives.size(); }
    // the widgets in draw order (back to front), for tests
    void GetDrawOrder(std::vector<UIWidget *> &widgets) const;

protected:
    virtual ~UIGBuffer();

private:
    UIGBuffer(const UIGBuffer &);
    UIGBuffer &operator=(const UIGBuffer &);

    typedef std::multimap<float, UIWidget *> PrimitiveMap;      // +0x104 (header, size)
    PrimitiveMap m_primitives;
};

#endif
