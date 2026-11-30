// RemoteCreatureController.h -- the controller of every creature that is not the local player: dead reckoning of the server transforms.  The server sends
// DataTransform / DataTransformWithParent messages (UpdateTransform for the world); this controller stores the last server transform and moves / turns the
// creature towards it every frame with the speeds of the creature, snapping when the creature is too far away or stuck.
//
#ifndef SWG_CLIENT_GAME_OBJECT_REMOTECREATURECONTROLLER_H
#define SWG_CLIENT_GAME_OBJECT_REMOTECREATURECONTROLLER_H

#include "CreatureController.h"
#include "Transform.h"

class CellProperty;

class RemoteCreatureController : public CreatureController
{
public:
    explicit RemoteCreatureController(Object *newOwner);
    virtual ~RemoteCreatureController();

    static void install();
    static void remove();
    static void setDisableDeadReckoning(bool disable);
    static bool getDisableDeadReckoning();

    virtual void endBaselines();
    virtual float getTransformSendSpeed() const;
    virtual void setServerSnapDuration(float seconds);
    virtual bool isMoving() const;
    virtual float getTargetSpeed() const;

    // the owner was placed by the game (not the server): the transform is the new server transform in the world cell and the snap window opens for 0.5 s
    void teleport(const Transform &transformInWorld);

    // remember the server transform (in the space of the cell whose property is given)
    void setServerTransform(CellProperty *cell, const Transform &transform, float speed);
    // put the owner at the server transform immediately
    void snapToServerTransform(Object *cellObject, const Transform &transform);

    int getLastCounter() const { return m_lastCounter; }
    const Transform &getServerTransform() const { return m_serverTransform; }
    Object *getServerCellObject() const { return m_serverCell.getPointer(); }
    float getCurrentSpeed() const { return m_currentSpeed; }
    float getSmoothedSpeed() const { return m_smoothedSpeed; }
    bool isSnapActive() const { return m_snapActive; }
    float getLastMoveDistance() const { return m_lastMoveDistance; }
    float getStuckTime() const { return m_stuckTime; }
    const Vector &getLastPosition() const { return m_lastPosition; }

protected:
    virtual float realAlter(float time);
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message);
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message);

private:
    RemoteCreatureController(const RemoteCreatureController &);
    RemoteCreatureController &operator=(const RemoteCreatureController &);

    int m_lastCounter;               // +0x58
    Watcher<Object> m_serverCell;    // +0x5c (vptr) / +0x60
    Transform m_serverTransform;     // +0x64
    float m_serverSpeed;             // +0x94
    float m_currentSpeed;            // +0x98
    float m_smoothedSpeed;           // +0x9c
    bool m_snapActive;               // +0xa0
    float m_snapDuration;            // +0xa4
    float m_snapElapsed;             // +0xa8
    Vector m_lastPosition;           // +0xac
    float m_lastMoveDistance;        // +0xb8
    float m_stuckTime;               // +0xbc
    float m_targetSpeed;             // +0xc0
};

#endif
