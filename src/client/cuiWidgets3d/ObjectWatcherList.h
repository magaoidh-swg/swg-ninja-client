// ObjectWatcherList.h -- an ObjectList that holds Watcher<Object>s: an object that is deleted elsewhere simply disappears from the list.  ObjectWatcherListCamera is the
// Camera that renders such lists.  Both are used by CuiWidget3dObjectListViewer (and by the character lod manager, which only references the list).
#ifndef SWG_CLIENT_CUIWIDGETS3D_OBJECTWATCHERLIST_H
#define SWG_CLIENT_CUIWIDGETS3D_OBJECTWATCHERLIST_H

#include "Watcher.h"
#include "clientGraphics/Camera.h"

#include <vector>

class Object;
class Texture;

class ObjectWatcherList
{
public:
    typedef std::vector<Watcher<Object> > WatcherVector;

    explicit ObjectWatcherList(int initialVectorSize = 0);
    ~ObjectWatcherList();

    void addObject(Object *object);
    void removeObject(const Object *object);
    void removeObjectByIndex(const Object *object, int index);  // the last entry takes the slot; the alter-safe copy gets a null at the object's entry
    void removeAll(bool deleteObjects = false);
    bool find(const Object *object, int *index = nullptr) const;
    int removeDeadObjects();                                    // returns the number of removed entries, the order of the others is kept

    void prepareToAlter();
    void alter(float time);
    void conclude();

    void setRegionOfInfluenceEnabled(bool enabled) const;
    void render(const Object *excludedObject) const;

    int getNumberOfObjects() const { return static_cast<int>(m_objects.size()); }
    Object *getObject(int index) const { return m_objects[static_cast<size_t>(index)].getPointer(); }
    bool isAltering() const { return m_altering; }

private:
    ObjectWatcherList(const ObjectWatcherList &);
    ObjectWatcherList &operator=(const ObjectWatcherList &);

    bool m_altering;               // +0
    WatcherVector m_objects;       // +4
    WatcherVector m_alterSafe;     // +8
};

class ObjectWatcherListCamera : public Camera
{
public:
    ObjectWatcherListCamera();
    virtual ~ObjectWatcherListCamera();

    void addObjectList(ObjectWatcherList *list);
    void removeObjectList(ObjectWatcherList *list);             // erase, the order of the others is kept
    void setViewObject(const Object *viewObject);
    void setTexture(Texture *texture);                          // fetches the new texture, releases the old one
    const Texture *getTexture() const { return m_texture; }
    int getNumberOfObjectLists() const { return static_cast<int>(m_objectLists.size()); }

protected:
    virtual void beginScene() const;
    virtual void drawScene() const;
    virtual void endScene() const;

private:
    ObjectWatcherListCamera(const ObjectWatcherListCamera &);
    ObjectWatcherListCamera &operator=(const ObjectWatcherListCamera &);

    std::vector<ObjectWatcherList *> m_objectLists;   // +0x1f8 (a pointer to the vector in the original)
    ConstWatcher<Object> m_viewObject;                // +0x1fc
    Texture *m_texture;                               // +0x204
};

#endif
