// ObjectListCamera.h -- a Camera that renders a fixed list of ObjectLists (used by the UI to draw 3d objects over a background texture, e.g. the character preview): the scene is
// the objects themselves, the environment of the pushed cell is the camera's texture.
#ifndef SWG_CLIENT_OBJECTSPECIAL_OBJECTLISTCAMERA_H
#define SWG_CLIENT_OBJECTSPECIAL_OBJECTLISTCAMERA_H

#include "Watcher.h"
#include "clientGraphics/Camera.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;
class ObjectList;
class Texture;

class ObjectListCamera : public Camera
{
public:
    explicit ObjectListCamera(int maximumNumberOfObjectLists);
    virtual ~ObjectListCamera();

    void addObjectList(const ObjectList *objectList);
    void removeObjectList(const ObjectList *objectList);
    void setTexture(Texture *texture);                                        // fetches the new texture, releases the old one
    void setViewObject(Object *viewObject);                                   // not rendered: the object the scene is seen from

    int getNumberOfObjectLists() const { return m_numberOfObjectLists; }
    const ObjectList *getObjectList(int index) const { return m_objectLists[index]; }
    const Texture *getTexture() const { return m_texture; }
    Object *getViewObject() const { return m_viewObject.getPointer(); }

    virtual void beginScene() const;
    virtual void drawScene() const;
    virtual void endScene() const;

private:
    ObjectListCamera(const ObjectListCamera &);
    ObjectListCamera &operator=(const ObjectListCamera &);

    int                   m_padding1f4;                   // +0x1f4 alignment gap of the original (same as RenderWorldCamera)
    int                   m_maximumNumberOfObjectLists;   // +0x1f8
    int                   m_numberOfObjectLists;          // +0x1fc
    const ObjectList    **m_objectLists;                  // +0x200
    Watcher<Object>       m_viewObject;                   // +0x204
    Texture              *m_texture;                      // +0x20c
};

SWG_ORIGINAL_LAYOUT(sizeof(ObjectListCamera) == 0x210, "ObjectListCamera is 0x210 bytes");

#endif
