// CuiObjectDataSource.h -- turns a UIDataSource (a list of UIData children in a .ui document) into game Objects for the 3D object widgets.
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIOBJECTDATASOURCE_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIOBJECTDATASOURCE_H

#include "Watcher.h"

#include <vector>

class Object;
class UIBaseObject;

class CuiObjectDataSource
{
public:
    class Callback
    {
    public:
        virtual void onObjectAdded(Object *object) = 0;     // slot 0
        virtual void onObjectRemoved(Object *object) = 0;   // slot 1
        virtual ~Callback() {}                              // slot 2
    };

    struct Entry
    {
        Entry() : owns(false) {}
        Watcher<Object> object;   // +0 (the Watcher is 8 bytes: vptr + target)
        bool owns;                // +8
    };

    CuiObjectDataSource();
    ~CuiObjectDataSource();

    void setDataSource(UIBaseObject *dataSource, Callback *callback);
    UIBaseObject *getDataSource() const { return m_dataSource; }
    const std::vector<Entry> &getObjects() const { return m_objects; }

    // reloads the objects from the current data source
    void load(Callback *callback);

private:
    CuiObjectDataSource(const CuiObjectDataSource &);
    CuiObjectDataSource &operator=(const CuiObjectDataSource &);

    void clearObjects(Callback *callback);
    void notifyAdded(Callback *callback);

    UIBaseObject *m_dataSource;                             // +0
    std::vector<Entry> m_objects;                           // +4 (a pointer to the vector in the original)
};

#endif
