// ObjectNotification.h -- base class of the objects that are told about Object state changes (see Object::addNotification).
//
#ifndef SWG_SHARED_OBJECT_OBJECTNOTIFICATION_H
#define SWG_SHARED_OBJECT_OBJECTNOTIFICATION_H

class Object;
class Vector;

class ObjectNotification
{
public:
    virtual int getPriority() const;                                                                        // slot 0
    virtual void addToWorld(Object &object) const;                                                          // slot 1
    virtual void removeFromWorld(Object &object) const;                                                     // slot 2
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const; // slot 3
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;                             // slot 4
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const; // slot 5
    virtual void cellChanged(Object &object, bool dueToParentChange) const;                                 // slot 6
    virtual void extentChanged(Object &object) const;                                                       // slot 7
    virtual void pobFixupComplete(Object &object) const;                                                    // slot 8
    virtual ~ObjectNotification();                                                                          // slot 9

protected:
    ObjectNotification();

private:
    ObjectNotification(const ObjectNotification &);
    ObjectNotification &operator=(const ObjectNotification &);
};

#endif
