// W3400Support.h -- TEST-ONLY drivers of the w34_00 tests: the per-frame rules of the client run frame by frame at a given frame rate, through the
// real classes (CockpitCamera, FreeChaseCamera, InputMap::handleRepeats, GroundSceneInput, the ship's refire timers).
// Every driver runs the v1.0 path (HighFrameRate inactive) or the paced path (HighFrameRate::setActiveForTesting(true)) of the SAME code;
// the reference is the v1.0 path at the original's 30 frames a second (frames of 1/30 s + 20 us + 10 us, as the limiter makes them: a frame a little longer than
// the pacing's frame, see w33_final_throttle_ramp_test).
#ifndef SWG_TESTS_W34_00_SUPPORT_H
#define SWG_TESTS_W34_00_SUPPORT_H

#include "W2305Support.h"

#include "CameraExternals.h"
#include "CockpitCamera.h"
#include "FreeChaseCamera.h"
#include "GroundSceneInput.h"
#include "HighFrameRate.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "MessageQueue.h"
#include "ShipTimer.h"
#include "SpaceControlMessages.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace W3400
{
    using namespace W2305;

    // the engine environment of tests/w23_05 with a stub graphics API and no alter scheduler (the cameras are altered by hand, as GroundScene alters the active one)
    inline void setUpEnvironment()
    {
        setUpObjectEnvironment();
        StubGraphicsApi::install();
        ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    }

    // the frame time of a run at `rate` frames a second; 30 is the original's limiter frame
    inline double frameSeconds(double rate) { return rate == 30.0 ? OriginalPacing::kFrameSeconds + 1.0e-5 : 1.0 / rate; }
    inline int framesFor(double seconds, double dt) { return static_cast<int>(std::ceil(seconds / dt - 1e-9)); }

    // ---- files of the fake loader (CameraExternals::hooks().loadFile) ---------------------------------------------------------------------------------------------------
    inline std::map<std::string, std::string> &files() { static std::map<std::string, std::string> f; return f; }
    inline bool fakeLoadFile(const char *name, std::vector<uint8_t> &out)
    {
        std::map<std::string, std::string>::const_iterator i = files().find(name ? name : "");
        if (i == files().end())
            return false;
        out.assign(i->second.begin(), i->second.end());
        return true;
    }
    inline std::string floatBytes(float v) { std::string s(4, '\0'); std::memcpy(&s[0], &v, 4); return s; }

    // camera/<name>.iff: CPIT / 0000 (FRAM empty, ZOOM, FRST, 3OFF, 1OFF) -- CockpitCamera::load_0000
    inline std::string cockpitFile(const std::vector<float> &zooms, float firstPerson)
    {
        std::string zoom;
        for (float z : zooms)
            zoom += floatBytes(z);
        const std::string off = floatBytes(0.0f) + floatBytes(0.0f) + floatBytes(0.0f);
        return formS("CPIT", formS("0000", chunkS("FRAM", std::string(1, '\0')) + chunkS("ZOOM", zoom) + chunkS("FRST", floatBytes(firstPerson)) +
                                               chunkS("3OFF", off) + chunkS("1OFF", off)));
    }
    // camera/freechasecamera.iff: FCHS / 0000 (ZOOM, FRST, DEFH, PSHM, PSTM) -- FreeChaseCamera
    inline std::string chaseFile(const std::vector<float> &zooms)
    {
        std::string zoom;
        for (float z : zooms)
            zoom += floatBytes(z);
        return formS("FCHS", formS("0000", chunkS("ZOOM", zoom) + chunkS("FRST", floatBytes(0.5f)) + chunkS("DEFH", floatBytes(1.0f)) + chunkS("PSHM", std::string()) +
                                               chunkS("PSTM", std::string())));
    }

    // ---- the cockpit camera ---------------------------------------------------------------------------------------------------------------------------------------------
    struct CockpitRig
    {
        ClientShipObjectTemplate *shipTemplate = nullptr;
        ShipObject *ship = nullptr;
        CockpitCamera *camera = nullptr;
        MessageQueue queue;
        bool ok = false;

        CockpitRig()
        {
            files()["camera/w34_cockpit.iff"] = cockpitFile({ 2.0f, 5.0f, 10.0f, 20.0f, 30.0f, 40.0f, 50.0f, 60.0f }, 1.0f);
            CameraExternals::hooks().loadFile = &fakeLoadFile;
            ship = makeShip(shipTemplate);
            if (!ship)
                return;
            camera = new CockpitCamera;
            camera->load("camera/w34_cockpit.iff");
            camera->setMessageQueue(&queue);
            camera->setShipTargetForTesting(ship);
            camera->setActive(true);
            ok = camera->isActive() && camera->getShipTarget() == ship;
        }
        ~CockpitRig()
        {
            if (camera)
            {
                camera->setActive(false);
                delete camera;
            }
            delete ship;
            delete shipTemplate;
        }
        // one frame: the messages of the frame, then the alter with the frame time (GroundScene alters the active camera with it)
        void frame(float dt, const std::vector<std::pair<int, float> > &messages)
        {
            for (const std::pair<int, float> &m : messages)
                queue.appendMessage(m.first, m.second, static_cast<uint32_t>(0));
            queue.beginFrame();
            camera->alter(dt);
        }
    };

    // the joystick look with the camera lock: `stick` on both axes for `holdSeconds`, the yaw / pitch at the end of every frame
    struct LookSample { double time; float yaw; float pitch; };
    inline std::vector<LookSample> runCockpitLook(bool improved, double rate, float stick, double holdSeconds)
    {
        std::vector<LookSample> samples;
        HighFrameRate::setActiveForTesting(improved);
        {
            CockpitRig rig;
            if (rig.ok)
            {
                const double dt = frameSeconds(rate);
                double now = 0.0;
                const int frames = framesFor(holdSeconds, dt);
                for (int i = 0; i < frames; ++i)
                {
                    now += dt;
                    rig.frame(static_cast<float>(dt), { { SpaceControllerMessage::CM_cameraLock, 1.0f }, { SpaceControllerMessage::CM_yaw, stick },
                                                        { SpaceControllerMessage::CM_pitch, stick } });
                    samples.push_back(LookSample{ now, rig.camera->getYaw(), rig.camera->getPitch() });
                }
            }
        }
        HighFrameRate::setActiveForTesting(false);
        return samples;
    }

    // the zoom key held for `holdSeconds` (its repeat CM_cameraZoom 0x5c once a frame; -1 zooms out): the zoom setting at the end
    inline int runCockpitZoomKey(bool improved, double rate, double holdSeconds)
    {
        int setting = -1;
        HighFrameRate::setActiveForTesting(improved);
        {
            CockpitRig rig;
            if (rig.ok)
            {
                const double dt = frameSeconds(rate);
                const int frames = framesFor(holdSeconds, dt);
                for (int i = 0; i < frames; ++i)
                    rig.frame(static_cast<float>(dt), { { SpaceControllerMessage::CM_cameraZoom, -1.0f } });
                setting = rig.camera->getZoomSetting();
            }
        }
        HighFrameRate::setActiveForTesting(false);
        return setting;
    }

    // ---- the chase camera's zoom key ---------------------------------------------------------------------------------------------------------------------------------
    inline int runChaseZoomKey(bool improved, double rate, double holdSeconds)
    {
        files()["camera/freechasecamera.iff"] = chaseFile({ 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f, 16.0f });
        CameraExternals::hooks().loadFile = &fakeLoadFile;
        // the target object stands for the creature (the camera copies its transform; no controller, no mount, no states)
        Object *(*const getCreature)(Object *) = CameraExternals::hooks().getCreature;
        CameraExternals::hooks().getCreature = [](Object *target) -> Object * { return target; };
        int setting = -1;
        HighFrameRate::setActiveForTesting(improved);
        {
            FreeChaseCamera::setCurrentSetting(0);
            MessageQueue queue;
            Object *target = new Object;
            FreeChaseCamera *camera = new FreeChaseCamera;
            camera->setMessageQueue(&queue);
            camera->setTarget(target);
            camera->setActive(true);
            const double dt = frameSeconds(rate);
            const int frames = framesFor(holdSeconds, dt);
            for (int i = 0; i < frames; ++i)
            {
                queue.appendMessage(FreeChaseCamera::MSG_zoomStep, -1.0f, static_cast<uint32_t>(0));
                queue.beginFrame();
                camera->alter(static_cast<float>(dt));
            }
            setting = FreeChaseCamera::getCurrentSetting();
            camera->setActive(false);
            delete camera;
            delete target;
            FreeChaseCamera::setCurrentSetting(0);
        }
        HighFrameRate::setActiveForTesting(false);
        CameraExternals::hooks().getCreature = getCreature;
        return setting;
    }

    // ---- the input map's key repeats -------------------------------------------------------------------------------------------------------------------------------------
    inline std::map<std::string, std::vector<uint8_t> > &inputFiles() { static std::map<std::string, std::vector<uint8_t> > f; return f; }

    inline void writeEvent(IffWriter &w, int message, float value)
    {
        w.insertChunkData<int32_t>(message);
        w.insertChunkData<float>(value);
        w.insertChunkString("");
    }
    // the command file: CMD_autoRepeat (a repeat start delay, as the chat / UI / ship weapon group keys of the client's maps: press 501, repeat 501) and CMD_held
    // (no delay, as the walk / zoom / ship stick keys: press 502, repeat 503); key 30 and key 31
    inline void installInputMap()
    {
        IffWriter c;
        c.insertForm(TAG_STR("CMDS"));
        c.insertForm(TAG_STR("0006"));
        c.insertForm(TAG_STR("CATE"));
        c.insertChunk(TAG_STR("NAME"));
        c.insertChunkString("test");
        c.exitChunk();
        const struct { const char *name; bool delay; int press; int repeat; } cmds[] = { { "CMD_autoRepeat", true, 501, 501 }, { "CMD_held", false, 502, 503 } };
        for (const auto &cmd : cmds)
        {
            c.insertChunk(TAG_STR("CMD "));
            c.insertChunkString(cmd.name);
            c.insertChunkData<uint32_t>(1);              // a button
            c.insertChunkData<uint8_t>(0);               // not user defined
            c.insertChunkData<uint8_t>(cmd.delay ? 1 : 0);
            writeEvent(c, cmd.press, 1.0f);              // press, repeat, release, reset (the file order)
            writeEvent(c, cmd.repeat, 1.0f);
            writeEvent(c, 0, 0.0f);
            writeEvent(c, 0, 0.0f);
            c.exitChunk();
        }
        c.exitForm();
        c.exitForm();
        c.exitForm();
        inputFiles()["input/w34_cmds.iff"] = c.data();

        IffWriter m;
        m.insertForm(TAG_STR("IMAP"));
        m.insertForm(TAG_STR("0006"));
        m.insertForm(TAG_STR("CMDS"));
        m.insertChunk(TAG_STR("NAME"));
        m.insertChunkString("input/w34_cmds.iff");
        m.exitChunk();
        m.exitForm();
        m.insertForm(TAG_STR("SHFT"));
        for (const char *tag : { "KEY ", "MOSB", "JOYB" })
        {
            m.insertForm(TAG_STR(tag));
            m.exitForm();
        }
        m.exitForm();
        m.insertForm(TAG_STR("MAP "));
        m.insertChunk(TAG_STR("INFO"));
        m.insertChunkData<uint32_t>(0);
        m.insertChunkData<uint8_t>(0);
        m.exitChunk();
        m.insertForm(TAG_STR("KEYS"));
        const struct { int key; const char *cmd; } binds[] = { { 30, "CMD_autoRepeat" }, { 31, "CMD_held" } };
        for (const auto &b : binds)
        {
            m.insertChunk(TAG_STR("DATA"));
            m.insertChunkData<int32_t>(b.key);
            m.insertChunkString(b.cmd);
            m.exitChunk();
        }
        m.exitForm();
        m.exitForm();
        m.exitForm();
        m.exitForm();
        inputFiles()["input/w34_map.iff"] = m.data();
        InputMap::setFileReader([](const char *path, std::vector<uint8_t> &out) -> bool {
            std::map<std::string, std::vector<uint8_t> >::const_iterator it = inputFiles().find(path ? path : "");
            if (it == inputFiles().end())
                return false;
            out = it->second;
            return true;
        });
    }

    // key `key` held for `holdSeconds`: the times of the messages `message` the map sends (the press, then the repeats of InputMap::handleRepeats, one call a frame
    // with the frame time as the IOET_Update does)
    inline std::vector<double> runKeyRepeat(bool improved, double rate, int key, int message, double holdSeconds)
    {
        std::vector<double> times;
        HighFrameRate::setActiveForTesting(improved);
        {
            MessageQueue queue;
            InputMap map("input/w34_map.iff", nullptr, &queue);
            const double dt = frameSeconds(rate);
            const int frames = framesFor(holdSeconds, dt);
            double now = 0.0;
            for (int i = 0; i < frames; ++i)
            {
                if (i == 0)
                {
                    IoEvent down;
                    std::memset(&down, 0, sizeof(down));
                    down.type = IOET_KeyDown;
                    down.arg1 = 0;
                    down.arg2 = key;
                    map.processEvent(&down);
                }
                map.handleRepeats(static_cast<float>(dt));
                queue.beginFrame();
                for (int k = 0; k < queue.getNumberOfMessages(); ++k)
                {
                    int m = 0;
                    float v = 0.0f;
                    queue.getMessage(k, &m, &v);
                    if (m == message)
                        times.push_back(now);
                }
                now += dt;
            }
        }
        HighFrameRate::setActiveForTesting(false);
        return times;
    }

    // ---- the mouse look ----------------------------------------------------------------------------------------------------------------------------------------------------
    // a hand that moves the mouse at `pixelsPerSecond` from `start` to `stop` seconds; the device reports whole pixels (the frame gets the pixels its time brings)
    struct MouseMotion
    {
        double start, stop, pixelsPerSecond;
        double pixelsUntil(double t) const
        {
            const double a = t < start ? start : (t > stop ? stop : t);
            return (a - start) * pixelsPerSecond;
        }
    };
    inline GroundSceneInput::MouseLookInput mouseInput(int dx, double smoothing)
    {
        GroundSceneInput::MouseLookInput in;
        std::memset(&in, 0, sizeof(in));
        in.viewportLeft = 0.0f;
        in.viewportTop = 0.0f;
        in.viewportRight = 1920.0f;
        in.viewportBottom = 1080.0f;
        in.mouseDeltaX = dx;
        in.mouseDeltaY = 0;
        in.smoothing = smoothing;
        in.cameraMode = 0;
        return in;
    }
}

#endif
