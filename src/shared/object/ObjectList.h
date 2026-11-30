// ObjectList.h -- an unordered list of Object pointers with an alter-safe snapshot, the building block of the World's object lists.
//
#ifndef SWG_SHARED_OBJECT_OBJECTLIST_H
#define SWG_SHARED_OBJECT_OBJECTLIST_H

#include <vector>

class Object;

class ObjectList
{
public:
    explicit ObjectList(int initialVectorSize = 0);
    ~ObjectList();

    void addObject(Object *object);
    void removeObject(const Object *object);
    void removeAll(bool deleteObjects = false);

    bool isEmpty() const;
    int getNumberOfObjects() const;

    Object *getObject(int index);
    const Object *getObject(int index) const;
    Object *operator[](int index);
    const Object *operator[](int index) const;

    bool find(const Object *objectToCheck, int *index = nullptr) const;
    void removeObjectByIndex(const Object *object, int index);

    void addToWorld();
    void removeFromWorld();

    void prepareToAlter();
    float alter(float time);
    void conclude();

    void setRegionOfInfluenceEnabled(bool enabled) const;
    void render(const Object *excludedObject) const;

private:
    ObjectList(const ObjectList &);
    ObjectList &operator=(const ObjectList &);

    typedef std::vector<Object *> ObjectVector;
    bool m_altering;                       // +0
    ObjectVector *m_objectVector;          // +4
    ObjectVector *m_alterSafeObjectVector; // +8
};

#endif
