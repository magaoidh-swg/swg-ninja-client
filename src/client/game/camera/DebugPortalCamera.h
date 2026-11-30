// DebugPortalCamera.h -- the debug camera that flies through the portals and cells of a building (GroundScene camera 5, the "intro camera"): moved by the input messages of the
// ground input map of scene +0x50 (mouse look, walk keys), it can record a camera path with way points and play it back with a dead reckoning model while it measures the frame
// rate.  GroundScene::draw uses it as the camera of the intro spin (the world around the player is drawn from it once the scene is built).
//
#ifndef SWG_CLIENT_GAME_CAMERA_DEBUGPORTALCAMERA_H
#define SWG_CLIENT_GAME_CAMERA_DEBUGPORTALCAMERA_H

#include "GameCamera.h"
#include "Transform.h"
#include "Watcher.h"

#include <vector>

class DeadReckoningModel;
class MessageQueue;
class Object;

#pragma pack(push, 4)
class DebugPortalCamera : public GameCamera
{
public:
    enum Keys { K_up, K_down, K_left, K_right, K_button, K_COUNT };
    enum Mode { M_normal, M_record, M_playback };

    // the input messages the camera answers (the numbers the InputMap sends)
    enum Message
    {
        MSG_strafeLeft = 0x52,                 // sets keys[left]
        MSG_strafeRight = 0x53,                // sets keys[right]
        MSG_moveBackward = 0x55,               // sets keys[down]
        MSG_yaw = 0x5a,                        // yaw += value
        MSG_pitch = 0x5b,                      // pitch += value
        MSG_moveForward = 0x7c,                // sets keys[up]
        MSG_fast = 0x99,                       // sets keys[button]
        MSG_cameraPathNormal = 0x121,          // back to the normal mode
        MSG_cameraPathAddWaypoint = 0x122,     // record the transform of the camera
        MSG_cameraPathPlayback = 0x123,        // play the recorded path back
        MSG_cameraPathDeleteLastWaypoint = 0x124,
        MSG_moveForwardAlt = 0x200             // sets keys[up] (the mouse walk)
    };

    // a file reader for loadPath (Iff::open through the TreeFile); the default reads the file by its path
    typedef bool (*ReadFileFunction)(const char *fileName, std::vector<unsigned char> &bytes);
    static void setReadFileFunction(ReadFileFunction function);
    // a file writer for savePath (Iff::write); the default writes the file by its path
    typedef bool (*WriteFileFunction)(const char *fileName, const std::vector<unsigned char> &bytes);
    static void setWriteFileFunction(WriteFileFunction function);

    DebugPortalCamera();
    virtual ~DebugPortalCamera();

    void setMessageQueue(const MessageQueue *queue) { m_queue = queue; }    // inlined by GroundScene::init (a store at +0x248)
    void setTarget(const Object *target) { m_target = target; }             // the watcher assignment
    const Object *getTarget() const { return m_target.getPointer(); }
    const MessageQueue *getMessageQueue() const { return m_queue; }

    virtual void setActive(bool active);
    virtual float alter(float elapsedTime);

    bool loadPath(const char *fileName);
    bool savePath(const char *fileName);
    void clearPath();
    float getPathTime() const { return m_pathTime; }
    void setPathTime(float pathTime) { m_pathTime = pathTime; }
    float getMinimumFrameRate() const { return m_minimumFrameRate; }
    float getMaximumFrameRate() const { return m_maximumFrameRate; }
    float getAverageFrameRate() const;

    // diagnostic / test access
    int getMode() const { return m_mode; }
    unsigned getPathLeg() const { return m_pathLeg; }
    const std::vector<Transform> &getPath() const { return *m_transformList; }
    bool getKey(int key) const { return m_keys[key]; }
    int getNumberOfFrameRates() const { return static_cast<int>(m_frameRateList->size()); }
    const std::vector<float> &getFrameRates() const { return *m_frameRateList; }
    const std::vector<float> &getFrameTimes() const { return *m_frameTimeList; }

protected:
    virtual void drawScene() const;

private:
    DebugPortalCamera(const DebugPortalCamera &);
    DebugPortalCamera &operator=(const DebugPortalCamera &);

    const MessageQueue *m_queue;                 // +0x248
    bool m_keys[K_COUNT];                        // +0x24c
    int m_vtuneCounter;                          // +0x254
    ConstWatcher<Object> m_target;               // +0x258 (vptr), +0x25c (target)
    int m_mode;                                  // +0x260
    std::vector<Transform> *m_transformList;     // +0x264
    unsigned m_pathLeg;                          // +0x268
    float m_pathTime;                            // +0x26c
    float m_pathLegTimerExpireTime;              // +0x270
    float m_pathLegTimerElapsed;                 // +0x274
    float m_minimumFrameRate;                    // +0x278
    float m_maximumFrameRate;                    // +0x27c
    std::vector<float> *m_frameRateList;         // +0x280
    std::vector<float> *m_frameTimeList;         // +0x284
    DeadReckoningModel *m_deadReckoningModel;    // +0x288
    void *m_playerCreatureController;            // +0x28c
};
#pragma pack(pop)

#endif
