// SpaceDeath.h -- the death of the player's ship: an IoWin that takes over the screen with its own camera when the server destroys the ship the player sits
// in (the DestroyShipMessage branch of the scene receiver).  The camera swings around the ship on one of six random curves while a random number
// of explosions go off on the hull; after the last one the ship breaks apart (ShipObject::handleFinalShipDestruction) and is hidden from the camera; the
// window closes itself when its stages are over, when the scene changes or when the connection server connection is closed.
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACEDEATH_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACEDEATH_H

#include "IoWin.h"
#include "Receiver.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"
#include "WaveForm.h"

#include <deque>
#include <utility>
#include <vector>

class Camera;
class ClientEffectTemplate;
class GameCamera;
class Iff;
class Object;
class ShipObject;

class SpaceDeath : public IoWin, public MessageDispatch::Receiver
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    // the scene/spacedeath.iff values (FORM SDTH, version 0000, chunk DATA): the four stage times, the explosion count range
    struct Data
    {
        float stageTime[4];            // defaults: 0 and 0 (until loaded), 6 (at least 1) and 1000
        int minimumExplosions;         // default 4
        int maximumExplosions;         // default 8
    };
    static const Data &getData();
    static void load_0000(Iff &iff);
    static void resetData();           // the initial values of the statics
    static const ClientEffectTemplate *getExplosionEffect();
    static bool getHideShipAfterExplosion();
    static void setHideShipAfterExplosion(bool hide);

    // the camera curves (one point per step, n + 1 points at t = 0, 1/n, ... clamped to [0, 1])
    enum { CameraCurveCount = 6 };
    static void buildCameraCurve(int which, WaveForm3D &curve, int numberOfPoints, float radius);
    typedef std::vector<std::pair<float, Vector> > CurvePoints;
    static void computeCameraCurvePoints(int which, int numberOfPoints, float radius, CurvePoints &points);   // the (time, point) pairs buildCameraCurve inserts
    static void buildRandomCameraCurve(WaveForm3D &curve, int numberOfPoints, float radius);
    static void scheduleExplosions(std::deque<float> &explosionTimes);
    static void scheduleExplosions(int randomDraw, std::deque<float> &explosionTimes);                // the same, with the Random::random() value given
    static void setDataForTest(const Data &data);

    // `sceneCamera` gives the start transform and the projection of the death camera
    SpaceDeath(const Camera *sceneCamera, ShipObject *ship, float severity, bool flag);
    virtual ~SpaceDeath();

    virtual IoResult processEvent(IoEvent *event);
    virtual void draw() const;
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // test / diagnostics support
    int getStage() const { return m_stage; }
    float getTimer() const { return m_timer; }
    const std::deque<float> &getExplosionTimes() const { return m_explosionTimes; }
    GameCamera *getCamera() const { return m_camera; }
    const Transform &getCameraOffset() const { return m_cameraOffset; }
    ShipObject *getShip() const { return m_ship; }
    float getSeverity() const { return m_severity; }
    // the camera of stages 2 and 3 without drawing
    void updateCamera() const;

private:
    SpaceDeath(const SpaceDeath &);
    SpaceDeath &operator=(const SpaceDeath &);

    // the camera target queue: the camera looks at a point that moves from one object to the next (only the ship is ever queued: the push
    // function has no caller)
    class CameraTargets
    {
    public:
        explicit CameraTargets(Object *object);
        ~CameraTargets();
        void push(Object *object, float duration);
        void update(float elapsedTime);
        void getPosition(Vector &position);

    private:
        struct Entry
        {
            Entry(Object *object, float duration) : m_object(object), m_duration(duration) {}
            Watcher<Object> m_object;
            float m_duration;
        };

        Watcher<Object> m_from;                   // +0x0
        Watcher<Object> m_to;                     // +0x8
        std::deque<Entry *> m_queue;              // +0x10
        Vector m_fromPosition;                    // +0x38
        Vector m_toPosition;                      // +0x44
        Vector m_position;                        // +0x50
        float m_elapsed;                          // +0x5c
        float m_duration;                         // +0x60
        float m_ratio;                            // +0x64
    };

    void nextStageAfter(float stageTime);
    void updateExplosions(float elapsedTime);
    void onSceneChanged();

    GameCamera *m_camera;                         // +0x18
    ShipObject *m_ship;                           // +0x1c
    float m_severity;                             // +0x20
    bool m_flag;                                  // +0x24
    WaveForm3D m_cameraCurve;                     // +0x28
    Transform m_cameraOffset;                     // +0x8c
    float m_timer;                                // +0xbc
    int m_stage;                                  // +0xc0
    std::deque<float> m_explosionTimes;           // +0xc4
    CameraTargets *m_cameraTargets;               // +0xec
};

#endif
