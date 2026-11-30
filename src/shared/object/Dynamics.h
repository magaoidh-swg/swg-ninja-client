// Dynamics.h -- abstract base of the per-object motion classes (Simple/Rotation/State/Pulse/Tracking/Spring/Seesaw, NOT part of this package).
//
#ifndef SWG_SHARED_OBJECT_DYNAMICS_H
#define SWG_SHARED_OBJECT_DYNAMICS_H

class Object;

class Dynamics
{
public:
    virtual ~Dynamics() = 0;                 // slot 0 (pure)
    virtual float alter(float time);

    Object *getOwner() const { return m_owner; }

protected:
    explicit Dynamics(Object *owner);
    Object *m_owner;                         // +4

private:
    Dynamics();
    Dynamics(const Dynamics &);
    Dynamics &operator=(const Dynamics &);
};

#endif
