// SwgCuiAttachmentList.h -- the list of attachments of a mail (the pre-CU client only knows waypoint attachments): one Renderable per attachment (a copy of the
// AttachmentData plus, for a waypoint, a client side ClientWaypointObject to draw), and the drag icon widget of a Renderable.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIATTACHMENTLIST_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIATTACHMENTLIST_H

#include "Unicode.h"

#include <vector>

class AttachmentData;
class CuiIconManagerCallback;
class Object;
class UIPage;
class UIWidget;

class SwgCuiAttachmentList
{
public:
    class Renderable
    {
    public:
        Renderable();
        ~Renderable();

        // the object icon of the attachment (a CuiWidget3dObjectListViewer through CuiIconViewer), a drag source carrying the attachment; NULL without an
        // object.  The default `callback` is the list's default callback (a default argument, as in the original); an explicit NULL is registered as NULL
        // passes its argument to registerObjectIcon unchanged.
        UIWidget *fetchIcon(bool doRegister = false, CuiIconManagerCallback *callback = SwgCuiAttachmentList::cms_defaultIconCallback) const;
        static void releaseIcon(UIWidget &widget);
        static void releaseIconsForPage(UIPage &page);

        Object *object;                                                  // +0
        AttachmentData *attachmentData;                                  // +4

    private:
        Renderable &operator=(const Renderable &);
        Renderable(const Renderable &);
    };

    typedef std::vector<Renderable *> RenderableVector;
    typedef std::vector<AttachmentData *> Attachments;

    SwgCuiAttachmentList();
    ~SwgCuiAttachmentList();

    void set(const Attachments &attachments);
    const RenderableVector &get() const { return *m_rv; }
    const Renderable *get(int index) const;
    Renderable *get(int index);
    void clear();
    bool empty() const;
    Renderable *push_back(const AttachmentData &ad);
    void erase(int index);
    int size() const;
    void constructOob(Unicode::String &oob) const;

    static int getInstanceCount() { return ms_instanceCount; }
    static CuiIconManagerCallback *getDefaultIconCallback() { return cms_defaultIconCallback; }

private:
    SwgCuiAttachmentList(const SwgCuiAttachmentList &);
    SwgCuiAttachmentList &operator=(const SwgCuiAttachmentList &);

    RenderableVector *m_rv;                                              // +0

    static CuiIconManagerCallback *cms_defaultIconCallback;
    static int ms_instanceCount;
};

#endif
