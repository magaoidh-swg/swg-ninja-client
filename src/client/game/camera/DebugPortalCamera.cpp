// DebugPortalCamera.cpp -- see DebugPortalCamera.h for the layout.
//
// Numerical fidelity: the original is x87 code; the statements replay the evaluation order and the store points of the machine code (CameraMath.h, X87::Rounder).
#include "DebugPortalCamera.h"

#include "CameraExternals.h"
#include "CameraMath.h"
#include "Clock.h"
#include "ConfigClientGame.h"
#include "DeadReckoningModelOmniDirectional.h"
#include "CellProperty.h"
#include "Iff.h"
#include "MessageQueue.h"
#include "Object.h"
#include "ShaderTemplateList.h"
#include "Tag.h"
#include "clientGraphics/Graphics.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace CameraMath;

namespace
{
    const Tag TAG_PATH = TAG_STR("PATH");                     // 0x50415448
    const Tag TAG_0000 = TAG_STR("0000");                     // 0x30303030
    const Tag TAG_INFO = TAG_STR("INFO");                     // 0x494e464f
    const float cms_initialPathTime = 30.0f;                  // 0x41f00000
    const float cms_initialMinimumFrameRate = 1000.0f;        // 0x447a0000
    const float cms_slowSpeed = 7.0f;
    const float cms_fastSpeed = 30.0f;
    const unsigned cms_reserve = 0x2000;                      // 8 * 1024 entries of both frame lists

    DebugPortalCamera::ReadFileFunction s_readFile = nullptr;
    DebugPortalCamera::WriteFileFunction s_writeFile = nullptr;

    bool defaultReadFile(const char *fileName, std::vector<unsigned char> &bytes)
    {
        bool ok = false;
        if (FILE *const f = std::fopen(fileName, "rb"))
        {
            std::fseek(f, 0, SEEK_END);
            const long size = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (size >= 0)
            {
                bytes.resize(static_cast<size_t>(size));
                ok = size == 0 || std::fread(&bytes[0], 1, static_cast<size_t>(size), f) == static_cast<size_t>(size);
            }
            std::fclose(f);
        }
        return ok;
    }

    bool defaultWriteFile(const char *fileName, const std::vector<unsigned char> &bytes)
    {
        bool ok = false;
        if (FILE *const f = std::fopen(fileName, "wb"))
        {
            ok = bytes.empty() || std::fwrite(&bytes[0], 1, bytes.size(), f) == bytes.size();
            std::fclose(f);
        }
        return ok;
    }

    void appendBigEndian32(std::vector<unsigned char> &out, unsigned value)
    {
        out.push_back(static_cast<unsigned char>(value >> 24));
        out.push_back(static_cast<unsigned char>(value >> 16));
        out.push_back(static_cast<unsigned char>(value >> 8));
        out.push_back(static_cast<unsigned char>(value));
    }
}

void DebugPortalCamera::setReadFileFunction(ReadFileFunction function) { s_readFile = function; }
void DebugPortalCamera::setWriteFileFunction(WriteFileFunction function) { s_writeFile = function; }

// GameCamera, the queue / counters / watcher cleared, the mode and path leg 0, the path time 30, the leg timer 0 / 0, the frame rates 1000 / 0, the three lists
// (the two float lists reserve 0x2000 entries) and the dead reckoning model, the controller 0
DebugPortalCamera::DebugPortalCamera()
: GameCamera(),
  m_queue(nullptr),
  m_vtuneCounter(0),
  m_target(),
  m_mode(M_normal),
  m_transformList(new std::vector<Transform>),
  m_pathLeg(0),
  m_pathTime(cms_initialPathTime),
  m_pathLegTimerExpireTime(0.0f),
  m_pathLegTimerElapsed(0.0f),
  m_minimumFrameRate(cms_initialMinimumFrameRate),
  m_maximumFrameRate(0.0f),
  m_frameRateList(new std::vector<float>),
  m_frameTimeList(new std::vector<float>),
  m_deadReckoningModel(new DeadReckoningModelOmniDirectional),
  m_playerCreatureController(nullptr)
{
    for (int i = 0; i < K_COUNT; ++i)
        m_keys[i] = false;
    m_frameRateList->reserve(cms_reserve);
    m_frameTimeList->reserve(cms_reserve);
}

// The queue and the target are dropped, the three lists and the model deleted.
DebugPortalCamera::~DebugPortalCamera()
{
    m_queue = nullptr;
    m_target = nullptr;
    delete m_transformList;
    m_transformList = nullptr;
    delete m_frameRateList;
    m_frameRateList = nullptr;
    delete m_frameTimeList;
    m_frameTimeList = nullptr;
    delete m_deadReckoningModel;
    m_deadReckoningModel = nullptr;
    m_playerCreatureController = nullptr;
}

// becoming active without having been active takes the cell, the transform and the place one meter above of the target
void DebugPortalCamera::setActive(bool active)
{
    if (active && !isActive() && m_target.getPointer())
    {
        const Object *const target = m_target.getPointer();
        setParentCell(target->getParentCell());                                  // slot 13 (+0x34)
        CellProperty::setPortalTransitionsEnabled(false);
        setTransform_o2p(target->getTransform_o2p());                            // the 12 floats copied, then slot 22 (positionAndRotationChanged)
        CellProperty::setPortalTransitionsEnabled(true);
        // move_o(unitY): the rotation of the new transform applied to (0, 1, 0) with the sum (uz * m02 + uy * m01) + ux * m00 per row
        X87::Rounder r;
        const float(&m)[3][4] = getTransform_o2p().matrix;
        const Vector up = Vector::unitY;
        move_p(Vector(F(r(r(D(up.z) * m[0][2]) + r(D(up.y) * m[0][1])) + r(D(up.x) * m[0][0])),
                      F(r(r(D(up.z) * m[1][2]) + r(D(up.y) * m[1][1])) + r(D(up.x) * m[1][0])),
                      F(r(r(D(up.z) * m[2][2]) + r(D(up.y) * m[2][1])) + r(D(up.x) * m[2][0]))));
    }
    Object::setActive(active);
}

float DebugPortalCamera::alter(float elapsedTime)
{
    if (!isActive())
        return 0.0f;                                                              // alter again next frame

    for (int i = 0; i < K_COUNT; ++i)
        m_keys[i] = false;

    float yaw = 0.0f;
    float pitch = 0.0f;
    const int numberOfMessages = m_queue->getNumberOfMessages();
    for (int i = 0; i < numberOfMessages; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_queue->getMessage(i, &message, &value, static_cast<uint32_t *>(nullptr));
        switch (message)
        {
        case MSG_moveForward:
        case MSG_moveForwardAlt:
            m_keys[K_up] = true;
            break;
        case MSG_strafeLeft:
            m_keys[K_left] = true;
            break;
        case MSG_strafeRight:
            m_keys[K_right] = true;
            break;
        case MSG_moveBackward:
            m_keys[K_down] = true;
            break;
        case MSG_yaw:
        {
            X87::Rounder r;
            yaw = F(r(D(value) + D(yaw)));
            break;
        }
        case MSG_pitch:
        {
            X87::Rounder r;
            pitch = F(r(D(value) + D(pitch)));
            break;
        }
        case MSG_fast:
            m_keys[K_button] = true;
            break;
        case MSG_cameraPathNormal:
            m_mode = M_normal;
            break;
        case MSG_cameraPathAddWaypoint:
            m_mode = M_record;
            m_transformList->push_back(getTransform_o2w());
            break;
        case MSG_cameraPathDeleteLastWaypoint:
            m_mode = M_record;
            if (!m_transformList->empty())
                m_transformList->pop_back();
            break;
        case MSG_cameraPathPlayback:
        {
            // the player's PlayerCreatureController (Game::getPlayer, dynamic_cast of its controller)
            const CameraExternals::Hooks &env = CameraExternals::hooks();
            Object *const player = env.gameGetPlayer();
            m_playerCreatureController = player ? env.castToPlayerCreatureController(player) : nullptr;
            if (m_transformList->size() > 1)
            {
                X87::Rounder r;
                m_mode = M_playback;
                m_pathLeg = 0;
                m_pathLegTimerElapsed = 0.0f;
                m_pathLegTimerExpireTime = F(r(D(m_pathTime) / D(static_cast<int>(m_transformList->size() - 1))));
                m_frameRateList->clear();
                m_frameTimeList->clear();
                m_minimumFrameRate = cms_initialMinimumFrameRate;
                m_maximumFrameRate = 0.0f;
            }
            break;
        }
        default:
            break;
        }
    }

    if (m_mode == M_normal || m_mode == M_record)
    {
        X87::Rounder r;
        if (yaw != 0.0f)
            yaw_o(yaw);                                                           // Transform::yaw_l (+0x50), the re-orthonormalise counter, slot 21
        if (pitch != 0.0f)
            pitch_o(pitch);

        // the translation of the frame: 7 or 30 meters per second along the pressed keys, summed in the order up, down, left, right.  The step (speed * time) stays in an x87
        // register for the whole block (fmul, never stored); the machine code stores some products as floats before it adds them (the x term of down and left, the z
        // term of right, every term of up) and adds the others straight from the register: at 24 bit precision a register is as good as a float, at 53 bit it is not, and the
        // differential test runs both
        const float speed = m_keys[K_button] ? cms_fastSpeed : cms_slowSpeed;
        const double step = r(D(speed) * D(elapsedTime));
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (m_keys[K_up])
        {
            x = F(r(D(Vector::unitZ.x) * step));
            y = F(r(D(Vector::unitZ.y) * step));
            z = F(r(D(Vector::unitZ.z) * step));
        }
        if (m_keys[K_down])
        {
            const float xTerm = F(r(D(-Vector::unitZ.x) * step));                // stored
            x = F(r(D(xTerm) + D(x)));
            y = F(r(D(y) + r(D(-Vector::unitZ.y) * step)));
            z = F(r(D(z) + r(D(-Vector::unitZ.z) * step)));
        }
        if (m_keys[K_left])
        {
            const float xTerm = F(r(D(-Vector::unitX.x) * step));                // stored
            x = F(r(D(xTerm) + D(x)));
            y = F(r(D(y) + r(D(-Vector::unitX.y) * step)));
            z = F(r(D(z) + r(D(-Vector::unitX.z) * step)));
        }
        if (m_keys[K_right])
        {
            const float zTerm = F(r(D(Vector::unitX.z) * step));                 // stored
            x = F(r(r(D(Vector::unitX.x) * step) + D(x)));
            y = F(r(D(y) + r(D(Vector::unitX.y) * step)));
            z = F(r(D(z) + D(zTerm)));
        }
        move_p(rotateL2P_4361f0(getTransform_o2p(), Vector(x, y, z)));

        // keep the up vector pointing up: roll by the negated angle of the world up axis seen from the camera
        const Vector up = rotateP2L_571cb0(getTransform_o2w(), Vector::unitY);
        const float roll = -x87Atan2(up.x, up.y);
        if (roll != 0.0f)
            roll_o(roll);                                                         // Transform::roll_l
    }
    else
    {
        if (m_transformList->empty())
        {
            m_mode = M_normal;
            return GameCamera::alter(elapsedTime);
        }

        const float frameRate = Clock::invFrameTime();
        m_minimumFrameRate = frameRate < m_minimumFrameRate ? frameRate : m_minimumFrameRate;
        m_maximumFrameRate = m_maximumFrameRate < frameRate ? frameRate : m_maximumFrameRate;
        m_frameRateList->push_back(frameRate);
        m_frameTimeList->push_back(Clock::frameTime());

        if (m_transformList->size() - 1 <= m_pathLeg)
        {
            // the original remembers the number of recorded frames in a function static the first time: no behaviour
            m_mode = M_normal;
            return GameCamera::alter(elapsedTime);
        }

        // the step of a frame: the frame time, or 1 / the configured constant step rate
        X87::Rounder r;
        const float stepRate = ConfigClientGame::getDebugPortalCameraPathConstantStepRate();
        const double updateTime = stepRate == 0.0f ? D(elapsedTime) : r(1.0 / D(stepRate));
        const double newElapsed = r(updateTime + D(m_pathLegTimerElapsed));
        m_pathLegTimerElapsed = F(newElapsed);
        if (D(m_pathLegTimerExpireTime) <= newElapsed)
        {
            m_pathLegTimerElapsed = 0.0f;
            ++m_pathLeg;
        }

        // The frame that moves the camera into the last leg reads the transform one past the end of the list (the original indexes list[leg + 1] with leg = size - 1 and gets
        // stale heap memory for the end of that frame's leg; the next frame sees leg >= size - 1 and ends the playback).  The reconstruction uses the last way point instead of
        // reading outside the vector, so that frame's transform is the one place where the two differ.
        const size_t endIndex = m_pathLeg + 1 < m_transformList->size() ? m_pathLeg + 1 : m_transformList->size() - 1;
        m_deadReckoningModel->set((*m_transformList)[m_pathLeg], Vector::zero, (*m_transformList)[endIndex], Vector::zero);
        const float t = m_pathLegTimerExpireTime == 0.0f ? 0.0f : F(r(D(m_pathLegTimerElapsed) / D(m_pathLegTimerExpireTime)));
        Transform transform = Transform::identity;
        m_deadReckoningModel->computeTransform(t, transform);
        setTransform_o2p(transform);                                              // the 12 floats copied, slot 22
        if (ConfigClientGame::getDebugPortalCameraPathDragPlayer())
            CameraExternals::hooks().playerControllerWarpClient(m_playerCreatureController, transform);
    }
    return GameCamera::alter(elapsedTime);
}

// the camera's scene, then (in the record mode with a way point at least) the recorded path: a frame and a red unit box at every way point, yellow lines between them
// and from the last one to a point one meter below the camera
void DebugPortalCamera::drawScene() const
{
    GameCamera::drawScene();
    if (m_mode == M_record && !m_transformList->empty())
    {
        Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorZStaticShader(), 0);
        const std::vector<Transform> &path = *m_transformList;
        for (size_t i = 0; i < path.size(); ++i)
        {
            Graphics::setObjectToWorldTransformAndScale(path[i], Vector::xyz111);
            Graphics::drawFrame(1.0f, 0);
            const Vector half(Vector::xyz111.x * 0.5f, Vector::xyz111.y * 0.5f, Vector::xyz111.z * 0.5f);
            const Vector negativeHalf(Vector::xyz111.x * -0.5f, Vector::xyz111.y * -0.5f, Vector::xyz111.z * -0.5f);
            Graphics::drawBox(negativeHalf, half, VectorArgb::solidRed);
        }
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        for (size_t i = 0; i + 1 < path.size(); ++i)
            Graphics::drawLine(path[i].getPosition_p(), path[i + 1].getPosition_p(), VectorArgb::solidYellow);
        const Vector here = getTransform_o2w().getPosition_p();
        Graphics::drawLine(path.back().getPosition_p(), Vector(here.x - Vector::unitY.x, here.y - Vector::unitY.y, here.z - Vector::unitY.z), VectorArgb::solidYellow);
    }
}

// FORM PATH { FORM 0000 { INFO [float path time], PATH [transforms of 0x30 bytes] } }; the camera moves to the first way point.  false when the file does not exist.
bool DebugPortalCamera::loadPath(const char *fileName)
{
    std::vector<unsigned char> bytes;
    if (!(s_readFile ? s_readFile : &defaultReadFile)(fileName, bytes))
        return false;
    Iff iff(std::vector<uint8_t>(bytes.begin(), bytes.end()));
    if (iff.enterForm(TAG_PATH) && iff.enterForm(TAG_0000))
    {
        if (iff.enterChunk(TAG_INFO))
        {
            m_pathTime = iff.read_float();
            iff.exitChunk();
        }
        if (iff.enterChunk(TAG_PATH))
        {
            m_transformList->clear();
            const size_t count = iff.getChunkLengthLeft() / sizeof(Transform);
            for (size_t i = 0; i < count; ++i)
            {
                Transform transform;
                float values[12];
                iff.read_bytes(values, sizeof(values));
                std::memcpy(transform.matrix, values, sizeof(values));
                m_transformList->push_back(transform);
            }
            iff.exitChunk();
        }
        iff.exitForm();
        iff.exitForm();
    }
    if (!m_transformList->empty())
        setTransform_o2p(m_transformList->front());                              // the first way point
    return true;
}

// the same file written (an Iff of 0x400 bytes that grows, Iff::write to the file); false when the file cannot be written
bool DebugPortalCamera::savePath(const char *fileName)
{
    const unsigned count = static_cast<unsigned>(m_transformList->size());
    const unsigned pathChunkSize = count * sizeof(Transform);
    const unsigned infoChunk = 8 + 4;
    const unsigned pathChunk = 8 + pathChunkSize;
    const unsigned innerFormSize = 4 + infoChunk + pathChunk;
    const unsigned outerFormSize = 4 + 8 + innerFormSize;
    std::vector<unsigned char> bytes;
    bytes.reserve(8 + outerFormSize);
    appendBigEndian32(bytes, TAG_FORM);
    appendBigEndian32(bytes, outerFormSize);
    appendBigEndian32(bytes, TAG_PATH);
    appendBigEndian32(bytes, TAG_FORM);
    appendBigEndian32(bytes, innerFormSize);
    appendBigEndian32(bytes, TAG_0000);
    appendBigEndian32(bytes, TAG_INFO);
    appendBigEndian32(bytes, 4);
    unsigned char pathTime[4];
    std::memcpy(pathTime, &m_pathTime, 4);
    bytes.insert(bytes.end(), pathTime, pathTime + 4);
    appendBigEndian32(bytes, TAG_PATH);
    appendBigEndian32(bytes, pathChunkSize);
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned char raw[sizeof(Transform)];
        std::memcpy(raw, (*m_transformList)[i].matrix, sizeof(raw));
        bytes.insert(bytes.end(), raw, raw + sizeof(raw));
    }
    return (s_writeFile ? s_writeFile : &defaultWriteFile)(fileName, bytes);
}

// the finish pointer of the way point list goes back to its start
void DebugPortalCamera::clearPath() { m_transformList->clear(); }

// the sum of the recorded frame rates (a register sum) over their number; 0 without any
float DebugPortalCamera::getAverageFrameRate() const
{
    if (m_frameRateList->empty())
        return 0.0f;
    X87::Rounder r;
    double sum = 0.0;
    for (size_t i = 0; i < m_frameRateList->size(); ++i)
        sum = r(sum + D((*m_frameRateList)[i]));
    return F(r(sum / D(static_cast<int>(m_frameRateList->size()))));
}
