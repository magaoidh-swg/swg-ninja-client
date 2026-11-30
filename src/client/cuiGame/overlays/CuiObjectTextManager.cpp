// CuiObjectTextManager.cpp -- see CuiObjectTextManager.h.
#include "CuiObjectTextManager.h"

#include "CuiGameColorManager.h"
#include "CuiStringIdsWho.h"
#include "Crc.h"
#include "Ftol.h"
#include "Message.h"
#include "Receiver.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>

using CuiOverlay::CuiOverlayHost;
using CuiOverlay::ObjectInfo;

namespace
{
    typedef std::map<int64_t, CuiObjectTextManager::HeadFramePair> HeadMap;
    typedef std::map<int64_t, CuiObjectTextManager::NameTime> NameMap;
    typedef std::map<uint32_t, UIImageStyle *> FactionMap;

    HeadMap s_headMap;
    NameMap s_objectNamesToDraw;
    FactionMap s_factionImageStyles;
    UIImageStyle *s_groupIcon = nullptr;
    bool s_installed = false;

    const char *const s_factionIconPath = "/styles.icon.faction";
    const char *const s_factionIconSuffix = "_logo";
    const char *const s_groupIconPath = "/Styles.Icon.Misc.match_group";
    const float s_timeoutFadeOut = 0.5f;

    const int32_t kSignGameObjectType = 0x200f;     // GOT_misc_sign
    const uint32_t kBuildingObjectTag = 0x53424f54; // 'SBOT'
    const uint32_t kTangibleObjectTag = 0x53544f54; // 'STOT'

    // the Listener of Game::SCENE_CHANGED (vtable, size 0xc; is its receiveMessage)
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver() { connectToMessage("Game::SCENE_CHANGED"); }
        void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message) override
        {
            if (message.getType() == MessageDispatch::MessageBase::makeMessageTypeFromString("Game::SCENE_CHANGED"))
                s_headMap.clear();
        }
    };
    Listener *s_listener = nullptr;

    // the sort/search order of NetworkId (signed high word, then unsigned low word == signed 64 bit)
    typedef std::vector<int64_t> IdVector;
    IdVector s_visited;                  // the objects whose name was drawn this frame

    std::vector<CuiOverlay::ObjectHandle> s_objectsInRange;

    // "(" + localize + ") " strings of the player flags, built on first use: the originals are the function-local statics
    Unicode::String flagText(const StringId &id)
    {
        Unicode::String s;
        s.push_back(static_cast<Unicode::unicode_char_t>('('));
        s += id.localize();
        s.push_back(static_cast<Unicode::unicode_char_t>(')'));
        s.push_back(static_cast<Unicode::unicode_char_t>(' '));
        return s;
    }

    // the player flag prefix (8a6270 lines 406-428 and 734-752): link dead; else away from keyboard; else helper and looking for group; followed by a new line
    void appendPlayerFlags(Unicode::String &text, const CuiOverlay::PlayerInfo &player)
    {
        static const Unicode::String strLinkDead = flagText(CuiStringIdsOverlayWho::link_dead());
        static const Unicode::String strAfk = flagText(CuiStringIdsOverlayWho::away_from_keyboard());
        static const Unicode::String strHelper = flagText(CuiStringIdsOverlayWho::helper());
        static const Unicode::String strLfg = flagText(CuiStringIdsOverlayWho::looking_for_group());
        if (player.linkDead)
            text += strLinkDead;
        else if (player.awayFromKeyBoard)
            text += strAfk;
        else
        {
            if (player.helper)
                text += strHelper;
            if (player.lookingForGroup)
                text += strLfg;
        }
        if (text.size() != 0)
            text.push_back(static_cast<Unicode::unicode_char_t>('\n'));
    }

    // the three differences stay in registers and are summed as (dz*dz + dy*dy) + dx*dx, then stored as a float
    float distanceSquared(const Vector &a, const Vector &b)
    {
        X87::Rounder q;
        const X87::Ext dx = q.e(a.x) - b.x;
        const X87::Ext dy = q.e(a.y) - b.y;
        const X87::Ext dz = q.e(a.z) - b.z;
        return (dz * dz + dy * dy + dx * dx).toFloat();
    }

    // the toggled names: dx and dy are stored as floats, dz stays in a register; (dz*dz + dy*dy) + dx*dx is compared unrounded
    X87::Ext distanceSquaredToggled(const X87::Rounder &q, const Vector &a, const Vector &b)
    {
        const float dx = (q.e(a.x) - b.x).toFloat();
        const float dy = (q.e(a.y) - b.y).toFloat();
        const X87::Ext dz = q.e(a.z) - b.z;
        return dz * dz + q.e(dy) * dy + q.e(dx) * dx;
    }

    // std::lower_bound over the sorted visited ids; true when the id is in the list
    bool wasDrawn(int64_t id)
    {
        const IdVector::const_iterator it = std::lower_bound(s_visited.begin(), s_visited.end(), id);
        return it != s_visited.end() && *it <= id;
    }

    int ftol(double v) { return SharedMath::ftolLow32(v); }

    // The two shrink branches of computeBestFitBoxExtent (the same instruction sequence): the x and y extents stay in registers, the z
    // extent is stored as a float; the x delta (extent * the float factor) is stored as a float, the y and z deltas stay in registers and are added to / subtracted
    // from the box corners from there.
    void shrinkBox(const X87::Rounder &q, float vMinX, float vMinY, float vMinZ, float vMaxX, float vMaxY, float vMaxZ, float kxz, float ky,
                   float &newMinX, float &newMinY, float &newMinZ, float &newMaxX, float &newMaxY, float &newMaxZ)
    {
        const X87::Ext sx = q.e(vMaxX) - vMinX;
        const X87::Ext sy = q.e(vMaxY) - vMinY;
        const float sz = (q.e(vMaxZ) - vMinZ).toFloat();
        const float dx = (sx * static_cast<double>(kxz)).toFloat();
        const X87::Ext dy = sy * static_cast<double>(ky);
        const X87::Ext dz = q.e(sz) * static_cast<double>(kxz);
        newMinX = (q.e(vMinX) + dx).toFloat();
        newMinY = (q.e(vMinY) + dy).toFloat();
        newMinZ = (q.e(vMinZ) + dz).toFloat();
        newMaxX = (q.e(vMaxX) - dx).toFloat();
        newMaxY = (q.e(vMaxY) - dy).toFloat();
        newMaxZ = (q.e(vMaxZ) - dz).toFloat();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiObjectTextManager::install(UIPage *root)
{
    s_listener = new Listener;

    if (!root)
        root = UIManager::gUIManager().GetRootPage();
    if (root)
    {
        UIBaseObject *const factionIcons = root->GetObjectFromPath(s_factionIconPath);
        if (factionIcons)
        {
            UIBaseObject::UIObjectList children;
            factionIcons->GetChildren(children);
            for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            {
                UIBaseObject *const obj = *i;
                if (obj->IsA(TUIImageStyle))
                {
                    std::string name(obj->GetName());
                    const size_t pos = name.find(s_factionIconSuffix, 0);
                    if (pos != std::string::npos)
                    {
                        name.erase(pos, name.size() - pos);
                        const uint32_t crc = Crc::normalizeAndCalculate(name.c_str());
                        if (s_factionImageStyles.find(crc) == s_factionImageStyles.end())
                        {
                            s_factionImageStyles[crc] = static_cast<UIImageStyle *>(obj);
                            obj->Attach(nullptr);
                        }
                    }
                }
            }
        }

        s_groupIcon = static_cast<UIImageStyle *>(root->GetObjectFromPath(s_groupIconPath, TUIImageStyle));
        if (s_groupIcon)
            s_groupIcon->Attach(nullptr);
    }
    s_installed = true;
}

void CuiObjectTextManager::remove()
{
    s_objectNamesToDraw.clear();
    delete s_listener;
    s_listener = nullptr;
    while (!s_factionImageStyles.empty())
    {
        s_factionImageStyles.begin()->second->Detach(nullptr);
        s_factionImageStyles.erase(s_factionImageStyles.begin());
    }
    if (s_groupIcon)
    {
        s_groupIcon->Detach(nullptr);
        s_groupIcon = nullptr;
    }
    s_installed = false;
}

void CuiObjectTextManager::reset()
{
    s_objectNamesToDraw.clear();
    s_headMap.clear();
}

bool CuiObjectTextManager::isInstalled() { return s_installed; }

const std::map<int64_t, CuiObjectTextManager::NameTime> &CuiObjectTextManager::getNameMap() { return s_objectNamesToDraw; }
const std::map<int64_t, CuiObjectTextManager::HeadFramePair> &CuiObjectTextManager::getHeadMap() { return s_headMap; }
void CuiObjectTextManager::setFactionIconForTest(uint32_t crc, UIImageStyle *style) { s_factionImageStyles[crc] = style; }
UIImageStyle *CuiObjectTextManager::getGroupIcon() { return s_groupIcon; }

// the faction icon of a tangible's pvp faction (null when there is none)
UIImageStyle *CuiObjectTextManager::getObjFactionIcon(uint32_t pvpFaction)
{
    if (pvpFaction != 0)
    {
        const FactionMap::const_iterator i = s_factionImageStyles.find(pvpFaction);
        if (i != s_factionImageStyles.end())
            return i->second;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// The box of the object's tangible extent narrowed to the part that carries the name: around the head joint of a skeletal appearance, around the
// collision sphere of a static one, otherwise the box shrunk by a fraction.
void CuiObjectTextManager::computeBestFitBoxExtent(const CuiOverlay::ObjectExtentInfo &info, Box &box)
{
    if (!info.hasAppearance)
        return;

    box.min = info.boxMin;
    box.max = info.boxMax;
    const float vMinX = info.boxMin.x, vMinY = info.boxMin.y, vMinZ = info.boxMin.z;
    const float vMaxX = info.boxMax.x, vMaxY = info.boxMax.y, vMaxZ = info.boxMax.z;
    X87::Rounder q;

    float newMinX, newMinY, newMinZ, newMaxX, newMaxY, newMaxZ;

    if (!info.isSkeletal)
    {
        if (info.hasCollisionSphere)
        {
            // the sphere's box: (r * 0.5, r, r * 0.5) around the center, then clamped into the box
            const float r = info.sphereRadius;
            const float half = static_cast<float>(q(r * 0.5));
            float minX = static_cast<float>(q(info.sphereCenter.x - half));
            float minY = static_cast<float>(q(info.sphereCenter.y - r));
            float minZ = static_cast<float>(q(info.sphereCenter.z - half));
            float maxX = static_cast<float>(q(info.sphereCenter.x + half));
            float maxY = static_cast<float>(q(info.sphereCenter.y + r));
            float maxZ = static_cast<float>(q(info.sphereCenter.z + half));
            newMaxX = (vMaxX <= maxX) ? vMaxX : maxX;
            newMinX = (minX < vMinX) ? vMinX : minX;
            newMaxY = (vMaxY <= maxY) ? vMaxY : maxY;
            newMinY = (minY < vMinY) ? vMinY : minY;
            newMaxZ = (vMaxZ <= maxZ) ? vMaxZ : maxZ;
            newMinZ = (minZ < vMinZ) ? vMinZ : minZ;
        }
        else
        {
            // shrink by 10% of x, 5% of y, 10% of z on every side (fmul dword 0.1f / 0.05f)
            shrinkBox(q, vMinX, vMinY, vMinZ, vMaxX, vMaxY, vMaxZ, 0.1f, 0.05f, newMinX, newMinY, newMinZ, newMaxX, newMaxY, newMaxZ);
        }
    }
    else if (info.hasHeadJoint)
    {
        // delta = (max - min) * 0.3f around the head joint, clamped into the box (every intermediate goes through a float Vector)
        const float sx = static_cast<float>(q(vMaxX - vMinX));
        const float sy = static_cast<float>(q(vMaxY - vMinY));
        const float sz = static_cast<float>(q(vMaxZ - vMinZ));
        const double k = static_cast<double>(0.3f);       // fmul dword
        const float mx = static_cast<float>(q(sx * k));
        const float my = static_cast<float>(q(sy * k));
        const float mz = static_cast<float>(q(sz * k));
        const float minX = static_cast<float>(q(info.headPosition.x - mx));
        const float minY = static_cast<float>(q(info.headPosition.y - my));
        const float minZ = static_cast<float>(q(info.headPosition.z - mz));
        const float maxX = static_cast<float>(q(info.headPosition.x + mx));
        const float maxY = static_cast<float>(q(info.headPosition.y + my));
        const float maxZ = static_cast<float>(q(info.headPosition.z + mz));
        newMaxX = (vMaxX <= maxX) ? vMaxX : maxX;
        newMinX = (minX < vMinX) ? vMinX : minX;
        newMaxY = (vMaxY <= maxY) ? vMaxY : maxY;
        newMinY = (minY < vMinY) ? vMinY : minY;
        newMaxZ = (vMaxZ <= maxZ) ? vMaxZ : maxZ;
        newMinZ = (minZ < vMinZ) ? vMinZ : minZ;
    }
    else
    {
        // a skeleton without a head joint: shrink by 20% of x, 10% of y, 20% of z on every side
        shrinkBox(q, vMinX, vMinY, vMinZ, vMaxX, vMaxY, vMaxZ, 0.2f, 0.1f, newMinX, newMinY, newMinZ, newMaxX, newMaxY, newMaxZ);
    }

    box.min = Vector(newMinX, newMinY, newMinZ);
    box.max = Vector(newMaxX, newMaxY, newMaxZ);
}

// the head point of the object, local to the object
Vector CuiObjectTextManager::computeCurHeadPoint_o(ObjectHandle object)
{
    CuiOverlay::ObjectExtentInfo extent;
    if (!CuiOverlayHost::get().describeExtent(object, extent) || !extent.hasAppearance)
        return Vector(0.0f, 0.0f, 0.0f);
    Box box;
    computeBestFitBoxExtent(extent, box);
    X87::Rounder q;
    return Vector(static_cast<float>(q((box.max.x + box.min.x) * 0.5)), box.max.y, static_cast<float>(q((box.max.z + box.min.z) * 0.5)));
}

// The head point follows the real one with a rate of (2, 5, 2) per second (4x faster upwards, 0.5x downwards for y); a cached point from the future
// resets to the zero vector with a warning ("time bad").
Vector CuiObjectTextManager::getCurrentObjectHeadPoint_o(ObjectHandle object)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const float curTime = host.getElapsedTime();
    CuiOverlay::ObjectInfo info;
    host.describe(object, info);
    const int64_t id = info.id;
    const float rateX = 2.0f, rateY = 5.0f, rateZ = 2.0f;

    HeadMap::iterator it = s_headMap.find(id);
    if (it == s_headMap.end())
    {
        const Vector cur = computeCurHeadPoint_o(object);
        s_headMap.insert(std::make_pair(id, HeadFramePair(cur, curTime)));
        return cur;
    }

    HeadFramePair &hfp = it->second;
    if (curTime > hfp.time)
    {
        X87::Rounder q;
        // dz, |dz|, rateY * dt * yFactor and tz stay in registers; dt, dy, dx, |dx|, rateZ * dt, rateX * dt, tx and ty are stored as floats
        const float deltaTime = (q.e(curTime) - hfp.time).toFloat();
        const Vector target = computeCurHeadPoint_o(object);
        const X87::Ext dz = q.e(target.z) - hfp.pos.z;
        const float dy = (q.e(target.y) - hfp.pos.y).toFloat();
        const float dx = (q.e(target.x) - hfp.pos.x).toFloat();
        const X87::Ext absDz = q.e(std::fabs(dz.v));
        const float absDx = std::fabs(dx);
        const float tz0 = (q.e(rateZ) * deltaTime).toFloat();
        const X87::Ext rateYdt = q.e(rateY) * deltaTime;
        const float rateXdt = (q.e(rateX) * deltaTime).toFloat();
        const double yFactor = (0.0f <= dy) ? 4.0 : 0.5;              // fmul dword 4.0f / 0.5f
        float tx = (q.e(rateXdt) * absDx).toFloat();
        float ty = (q.e(std::fabs(dy)) * (rateYdt * yFactor)).toFloat();
        X87::Ext tz = absDz * tz0;
        if (0.0f <= tx) { if (1.0f < tx) tx = 1.0f; } else tx = 0.0f;
        if (0.0f <= ty) { if (1.0f < ty) ty = 1.0f; } else ty = 0.0f;
        if (0.0 <= tz.v) { if (1.0 < tz.v) tz = q.e(1.0); } else tz = q.e(0.0);
        const float ny = (q.e(dy) * ty + hfp.pos.y).toFloat();
        const float nx = (q.e(dx) * tx + hfp.pos.x).toFloat();
        const float nz = (dz * tz + hfp.pos.z).toFloat();
        hfp.pos = Vector(nx, ny, nz);
        hfp.time = curTime;
        return hfp.pos;
    }

    if (curTime < hfp.time)
    {
        Warning("time bad");
        hfp.pos = Vector(0.0f, 0.0f, 0.0f);
    }
    hfp.time = curTime;
    return hfp.pos;
}

// the offset of the head point (the pre-CU function returns the member itself; the lastFrame member through the pointer)
int CuiObjectTextManager::getObjectHeadPointOffset(int64_t id, int *lastFrameOffset)
{
    const HeadMap::const_iterator it = s_headMap.find(id);
    if (it == s_headMap.end())
        return 0;
    if (lastFrameOffset)
        *lastFrameOffset = it->second.lastFrameOffset;
    return it->second.offset;
}

// an invalid id is ignored; a missing entry is created with the default HeadFramePair, then the member is overwritten
void CuiObjectTextManager::setObjectHeadPointOffset(int64_t id, int offset)
{
    if (id == 0)
        return;
    HeadMap::iterator it = s_headMap.find(id);
    if (it == s_headMap.end())
        it = s_headMap.insert(std::make_pair(id, HeadFramePair())).first;
    it->second.offset = offset;
}

// maxY, 10000 for an unknown id (also stored through the pointer)
int CuiObjectTextManager::getObjectHeadPointMaxY(int64_t id, int *lastFrameMaxY)
{
    const HeadMap::const_iterator it = s_headMap.find(id);
    if (it == s_headMap.end())
    {
        if (lastFrameMaxY)
            *lastFrameMaxY = 10000;
        return 10000;
    }
    if (lastFrameMaxY)
        *lastFrameMaxY = it->second.lastFrameMaxY;
    return it->second.maxY;
}

void CuiObjectTextManager::setObjectHeadPointMaxY(int64_t id, int maxY)
{
    if (id == 0)
        return;
    HeadMap::iterator it = s_headMap.find(id);
    if (it == s_headMap.end())
        it = s_headMap.insert(std::make_pair(id, HeadFramePair())).first;
    it->second.maxY = maxY;
}

bool CuiObjectTextManager::getObjectHeadPoint(ObjectHandle object, ObjectHandle camera, float offset, long &x, long &y)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    Vector head = getCurrentObjectHeadPoint_o(object);
    X87::Rounder q;
    head.y = (q.e(offset) * static_cast<double>(1.05f) + head.y).toFloat();      // fmul dword (1.05f), fadd, fstp
    CuiOverlay::ObjectInfo objectInfo;
    host.describe(object, objectInfo);
    const Vector world = objectInfo.o2w.rotateTranslate_l2p(head);

    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    const Vector inCamera = cameraInfo.o2w.rotateTranslate_p2l(world);        // Transform::rotateTranslate_p2l

    float sx = 0.0f, sy = 0.0f;
    if (!host.projectInCameraSpace(camera, inCamera, &sx, &sy, nullptr, false))
        return false;

    int lastFrameMaxY = 10000;
    getObjectHeadPointMaxY(objectInfo.id, &lastFrameMaxY);
    x = ftol(sx);
    const int yi = ftol(sy);
    y = (yi < lastFrameMaxY) ? yi : lastFrameMaxY;
    return true;
}

// line of sight from the camera position to the head point of the target (opaque solid geometry; only the target itself may be hit)
bool CuiObjectTextManager::canSeeInternal(const Vector &sourcePos, ObjectHandle sourceCell, ObjectHandle target, float &timeFactor)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    timeFactor = 1.0f;
    CuiOverlay::ObjectExtentInfo extent;
    if (!host.describeExtent(target, extent) || !extent.hasAppearance)
        return false;
    if (!host.isAppearanceLoaded(target))
        return false;
    const Vector head = getCurrentObjectHeadPoint_o(target);
    CuiOverlay::ObjectInfo info;
    host.describe(target, info);
    const Vector targetPos = info.o2w.rotateTranslate_l2p(head);      // the inline copy
    CuiOverlay::ObjectHandle hit = nullptr;
    const bool collided = host.collide(sourceCell, sourcePos, targetPos, hit);
    if (collided && hit != target)
        return false;
    timeFactor = 1.0f;
    return true;
}

bool CuiObjectTextManager::canSee(const Vector &sourcePos, ObjectHandle sourceCell, ObjectHandle target, float &timeFactor)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    CuiOverlay::ObjectInfo info;
    host.describe(target, info);
    HeadMap::iterator it = s_headMap.find(info.id);
    if (it == s_headMap.end())
    {
        const Vector cur = computeCurHeadPoint_o(target);
        HeadFramePair hfp(cur, host.getElapsedTime());
        it = s_headMap.insert(std::make_pair(info.id, hfp)).first;
    }
    HeadFramePair &hfp = it->second;
    if (!hfp.canSeeChecked)
    {
        hfp.canSee = canSeeInternal(sourcePos, sourceCell, target, hfp.canSeeTimeFactor);
        hfp.canSeeChecked = true;
    }
    timeFactor = hfp.canSeeTimeFactor;
    return hfp.canSee;
}

bool CuiObjectTextManager::canSee(ObjectHandle target, float &timeFactor)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const ObjectHandle camera = host.getCamera();
    if (!camera)
        return false;
    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    return canSee(cameraInfo.o2w.getPosition_p(), cameraInfo.parentCell, target, timeFactor);
}

// Entries of vanished objects go, entries not touched for 3 seconds go, the others start a new frame: this frame's offset / max y become last
// frame's and the visibility is asked again.
void CuiObjectTextManager::update()
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const float curTime = host.getElapsedTime();
    X87::Rounder q;
    for (HeadMap::iterator it = s_headMap.begin(); it != s_headMap.end();)
    {
        if (!host.findObject(it->first))
            s_headMap.erase(it++);
        else if (q.e(curTime) <= q.e(3.0) + it->second.time)          // fld 3.0f, fadd time, fcomp curTime: the sum is compared unrounded
        {
            HeadFramePair &hfp = it->second;
            hfp.lastFrameOffset = hfp.offset;
            hfp.lastFrameMaxY = hfp.maxY;
            hfp.offset = 0;
            hfp.maxY = 10000;
            hfp.canSeeChecked = false;
            ++it;
        }
        else
            s_headMap.erase(it++);
    }
    CuiGameColorManager::update(host.getFrameTime());
}

bool CuiObjectTextManager::setNameRender(ObjectHandle object, bool value, float timeIn, float timeOut, bool overrideInfiniteTimeout)
{
    CuiOverlay::ObjectInfo info;
    CuiOverlayHost::get().describe(object, info);
    const int64_t id = info.id;
    NameMap::iterator it = s_objectNamesToDraw.find(id);

    if (0.0f < timeOut)
    {
        if (timeOut <= s_timeoutFadeOut)
            timeOut = s_timeoutFadeOut;
    }

    if (it == s_objectNamesToDraw.end())
    {
        if (value)
        {
            NameTime nt;
            nt.timeIn = timeIn;
            nt.timeOut = timeOut;
            s_objectNamesToDraw.insert(std::make_pair(id, nt));
            return true;
        }
        return false;
    }

    NameTime &nt = it->second;
    if (!value)
    {
        // turning off: with a finite request, or an entry that is already infinite, the entry goes; an infinite request on a finite entry makes it infinite
        if (timeOut > 0.0f || nt.timeOut <= 0.0f)
        {
            const size_t erased = s_objectNamesToDraw.erase(id);
            return erased != 0;
        }
    }
    else if (!overrideInfiniteTimeout && nt.timeOut <= 0.0f)
        return false;

    nt.timeOut = timeOut;
    nt.timeIn = (nt.timeIn <= timeIn) ? nt.timeIn : timeIn;
    return false;
}

bool CuiObjectTextManager::toggleNameRender(ObjectHandle object, float timeOut, bool overrideInfiniteTimeout)
{
    if (!setNameRender(object, false, 0.0f, timeOut, overrideInfiniteTimeout))
        return setNameRender(object, true, 0.0f, timeOut, overrideInfiniteTimeout);
    return false;
}

void CuiObjectTextManager::renderTextAbove(ObjectHandle object, ObjectHandle camera, const Unicode::String &text, float opacity, const UIColor &color, UIImageStyle *imageStyle, UIImageStyle *imageStyle2)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    CuiOverlay::ObjectInfo info;
    host.describe(object, info);
    if (!info.isInWorld)
        return;

    const Vector head = getCurrentObjectHeadPoint_o(object);
    const Vector headWorld = info.o2w.rotateTranslate_l2p(head);
    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    const Vector inCamera = cameraInfo.o2w.rotateTranslate_p2l(headWorld);

    CuiOverlay::TextEnqueueInfo enqueue;
    enqueue.screenVect = Vector(0.0f, 0.0f, 0.0f);
    enqueue.worldDistance = 0.0f;
    enqueue.opacity = 1.0f;
    enqueue.backgroundOpacity = 1.0f;
    enqueue.textColor = UIColor(0, 0, 0, 255);
    enqueue.textWeight = CuiOverlay::TextEnqueueInfo::TW_normal;
    enqueue.textSize = 1.0f;
    enqueue.imageStyle = nullptr;
    enqueue.imageStyle2 = nullptr;
    enqueue.id = 0;
    enqueue.updateOffset = true;

    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    if (!host.projectInCameraSpace(camera, inCamera, &sx, &sy, &sz, false))
        return;

    int lastFrameMaxY = 10000;
    getObjectHeadPointMaxY(info.id, &lastFrameMaxY);
    const float maxY = static_cast<float>(lastFrameMaxY);
    if (maxY <= sy)
        sy = maxY;
    X87::Rounder q;
    enqueue.screenVect = Vector(sx, sy, (q.e(sz) * static_cast<double>(0.9f)).toFloat());      // fmul dword (0.9f)
    // dx is stored as a float, dy / dz stay in registers; sqrt((dz*dz + dy*dy) + dx*dx)
    const Vector objectPosition = info.o2w.getPosition_p();
    const Vector cameraPosition = cameraInfo.o2w.getPosition_p();
    const float dx = (q.e(cameraPosition.x) - objectPosition.x).toFloat();
    const X87::Ext dy = q.e(cameraPosition.y) - objectPosition.y;
    const X87::Ext dz = q.e(cameraPosition.z) - objectPosition.z;
    enqueue.worldDistance = q.sqrt(dz * dz + dy * dy + q.e(dx) * dx).toFloat();
    enqueue.opacity = opacity;
    enqueue.backgroundOpacity = 0.0f;
    enqueue.textColor = color;
    enqueue.imageStyle = imageStyle;
    enqueue.imageStyle2 = imageStyle2;
    enqueue.id = info.id;
    if (info.gameObjectType == static_cast<uint32_t>(kSignGameObjectType))
    {
        enqueue.textWeight = CuiOverlay::TextEnqueueInfo::TW_heavy;
        enqueue.worldDistance = static_cast<float>(q(enqueue.worldDistance * 0.25));
    }
    host.enqueueText(text, enqueue);
}

void CuiObjectTextManager::postFormatCreatureFlags(Unicode::String &text, const CuiOverlay::ObjectInfo &creature, bool hasPlayerObject, const CuiOverlay::PlayerInfo &player, ObjectHandle creatureHandle)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const Unicode::unicode_char_t newLine = static_cast<Unicode::unicode_char_t>('\n');
    const Unicode::unicode_char_t open = static_cast<Unicode::unicode_char_t>('(');
    const Unicode::unicode_char_t close = static_cast<Unicode::unicode_char_t>(')');
    if (creature.guildId != 0)
    {
        text += Unicode::narrowToWide(" <");
        text += host.getGuildAbbrev(creature.guildId);
        text += Unicode::narrowToWide(">");
    }
    if (hasPlayerObject)
    {
        if (player.displayingFactionRank)
        {
            const Unicode::String rank = host.getLocalizedFactionRank(creatureHandle);
            if (!rank.empty())
            {
                text.push_back(newLine);
                text.push_back(open);
                text += rank;
                text.push_back(close);
            }
        }
        if (!player.title.empty())
        {
            text.push_back(newLine);
            text.push_back(open);
            text += player.title;
            text.push_back(close);
        }
        if (player.privilege == 1)
        {
            text.push_back(newLine);
            text.push_back(open);
            text += CuiStringIdsOverlayWho::customer_service_representative().localize();
            text.push_back(close);
        }
        else if (player.privilege == 2)
        {
            text.push_back(newLine);
            text.push_back(open);
            text += CuiStringIdsOverlayWho::developer().localize();
            text.push_back(close);
        }
    }
}

// Draws the name of every object around the camera that the preferences select, then the explicitly toggled names that were not drawn yet.
void CuiObjectTextManager::drawObjectLabels(ObjectHandle camera)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const CuiOverlay::NamePreferences prefs = host.getNamePreferences();
    X87::Rounder q;

    const float range = prefs.objectNameRange;
    const float rangeSquared = static_cast<float>(q(static_cast<double>(range) * range));
    const float fadeStartSquared = static_cast<float>(q(q(static_cast<double>(range) * range) * 0.5));
    const float inverseFadeRange = static_cast<float>(1.0 / static_cast<double>(static_cast<float>(q(rangeSquared - fadeStartSquared))));

    const ObjectHandle player = host.getPlayerCreature();
    if (!player)
        return;
    CuiOverlay::ObjectInfo playerInfo;
    host.describe(player, playerInfo);

    // the creature the player looks at: its group id decides which other names are shown (a different group than the player's)
    int64_t lookAtGroup = 0;
    {
        const ObjectHandle target = host.findObject(playerInfo.lookAtTargetId);
        if (target)
        {
            CuiOverlay::ObjectInfo targetInfo;
            host.describe(target, targetInfo);
            if (targetInfo.isClientObject && targetInfo.isCreature)
                lookAtGroup = targetInfo.groupId;
        }
    }
    const bool otherGroupTarget = !(lookAtGroup == 0 || lookAtGroup == playerInfo.groupId);

    bool showAny = prefs.drawNetworkIds > 0 || prefs.drawObjectNames || prefs.drawPlayers || prefs.drawGroup || prefs.drawGuild || prefs.drawNpcs || otherGroupTarget ||
                   prefs.drawSigns;

    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    const ObjectHandle cameraCell = cameraInfo.parentCell;
    const Vector cameraPosition = cameraInfo.o2w.getPosition_p();
    const float frameTime = host.getFrameTime();

    s_visited.clear();
    Unicode::String text;

    if (prefs.drawNetworkIds != 0 || showAny)
    {
        const bool showSelf = prefs.drawSelfName || prefs.drawNetworkIds != 0;
        s_objectsInRange.clear();
        host.findObjectsInRange(cameraPosition, static_cast<float>(q(static_cast<double>(range) + range)), s_objectsInRange);

        size_t count = s_objectsInRange.size();
        for (size_t index = 0; index < count; ++index)
        {
            const ObjectHandle objectHandle = s_objectsInRange[index];
            if (!objectHandle)
                continue;
            CuiOverlay::ObjectInfo object;
            host.describe(objectHandle, object);
            if (!object.isClientObject)
                continue;
            if (objectHandle == player && !(prefs.drawNetworkIds != 0 || showSelf))
                continue;
            if (!(prefs.drawNetworkIds != 0 || objectHandle != player || showSelf))
                continue;

            const uint32_t gameObjectType = object.gameObjectType;
            bool creature = object.isCreature;
            bool showThis = showAny;
            // the handle of the tangible that carries the name (a creature, a sign, a tangible object)
            bool haveTangible = false;
            bool playerObject = false;
            int64_t riderToAdd = 0;

            if (!creature)
            {
                if (prefs.drawNetworkIds < 1)
                {
                    if (gameObjectType != static_cast<uint32_t>(kSignGameObjectType))
                        continue;
                    haveTangible = true;
                }
                else
                {
                    if (object.objectTypeTag == kBuildingObjectTag)
                    {
                        if (prefs.drawNetworkIds < 2)
                            continue;
                        haveTangible = true;
                    }
                    else if (object.objectTypeTag != kTangibleObjectTag)
                        haveTangible = object.isTangible;
                    else
                        haveTangible = true;
                }
            }
            else
            {
                playerObject = object.hasPlayerObject;
                haveTangible = true;
                if (object.mounted && object.riderDriverId != 0)
                    riderToAdd = object.riderDriverId;
            }
            if (riderToAdd != 0)
            {
                const ObjectHandle rider = host.findObject(riderToAdd);
                if (rider)
                {
                    s_objectsInRange.push_back(rider);
                    ++count;
                }
            }
            if (!haveTangible)
                continue;

            bool sameGroupAsTarget = false;
            if (prefs.drawNetworkIds == 0 && !prefs.drawObjectNames && objectHandle != player)
            {
                showThis = false;
                if (!object.isPlayerCharacter)
                {
                    if ((prefs.drawSigns && gameObjectType == static_cast<uint32_t>(kSignGameObjectType)) || (creature && prefs.drawNpcs))
                        showThis = true;
                }
                else
                {
                    if (prefs.drawPlayers)
                        showThis = true;
                    else if (prefs.drawGuild && creature && playerInfo.guildId != 0 && playerInfo.guildId == object.guildId)
                        showThis = true;
                }
                if (!showThis && prefs.drawGroup && creature && player)
                {
                    if (playerInfo.groupId != 0 && host.groupHasMember(playerInfo.groupId, object.id))
                        showThis = true;
                }
                if (otherGroupTarget && creature && object.groupId == lookAtGroup)
                    sameGroupAsTarget = true;
                else if (!showThis)
                    continue;
            }

            float timeFactor = 0.0f;
            if (!canSee(cameraPosition, cameraCell, objectHandle, timeFactor))
                continue;

            text.clear();
            if (playerObject)
                appendPlayerFlags(text, object.player);

            const Vector objectPosition = object.o2w.getPosition_p();
            float distance2 = distanceSquared(cameraPosition, objectPosition);
            if (gameObjectType == static_cast<uint32_t>(kSignGameObjectType))
                distance2 = static_cast<float>(q(distance2 * 0.25));
            if (prefs.drawNetworkIds != 0)
            {
                char buffer[128];
                std::snprintf(buffer, sizeof(buffer), "(%d) %I64i - ", static_cast<int>(object.authServerProcessId), static_cast<long long>(object.id));
                text += Unicode::narrowToWide(buffer);
                distance2 = 0.0f;
            }
            if (distance2 <= rangeSquared)
            {
                text += object.name;
                if (creature)
                {
                    postFormatCreatureFlags(text, object, playerObject, object.player, objectHandle);
                }
                if (prefs.drawNetworkIds != 0 && object.isShip && object.shipPilotId != 0)
                {
                    char buffer[128];
                    std::snprintf(buffer, 127, "\nPilot: %I64i - ", static_cast<long long>(object.shipPilotId));
                    text += Unicode::narrowToWide(buffer);
                    text += object.shipPilotName;
                }

                float opacity = 1.0f;
                if (fadeStartSquared < distance2)
                {
                    const float t = ((q.e(distance2) - fadeStartSquared) * inverseFadeRange).toFloat();      // fsub, fmul, fst
                    const float clamped = (1.0f <= t) ? 1.0f : t;
                    opacity = static_cast<float>(q(1.0 - clamped));
                }
                const NameMap::const_iterator entry = s_objectNamesToDraw.find(object.id);
                if (entry != s_objectNamesToDraw.end())
                {
                    const float inverse = static_cast<float>(q(1.0 - opacity));
                    if (distance2 < 9216.0f)
                    {
                        const float timeOut = entry->second.timeOut;
                        if (timeOut <= 0.0f || 0.5f <= timeOut)
                            opacity = 1.0f;
                        else
                        {
                            const X87::Ext fade = (q.e(0.5) - timeOut) / 0.5;
                            opacity = static_cast<float>(q(1.0 - (fade * q.e(inverse)).v));
                        }
                    }
                }

                const UIColor color = host.findColorForObject(objectHandle, true);
                UIImageStyle *const factionIcon = getObjFactionIcon(object.pvpFaction);
                renderTextAbove(objectHandle, camera, text, opacity, color, factionIcon, sameGroupAsTarget ? s_groupIcon : nullptr);
                s_visited.push_back(object.id);
            }
        }
        std::sort(s_visited.begin(), s_visited.end());
    }

    // the toggled names
    for (NameMap::iterator it = s_objectNamesToDraw.begin(); it != s_objectNamesToDraw.end();)
    {
        const ObjectHandle objectHandle = host.findObject(it->first);
        if (!objectHandle)
        {
            s_objectNamesToDraw.erase(it++);
            continue;
        }
        NameTime &nt = it->second;
        if (nt.timeIn <= 0.0f)
        {
            if (!wasDrawn(it->first))
            {
                CuiOverlay::ObjectInfo object;
                host.describe(objectHandle, object);
                const Vector objectPosition = object.o2w.getPosition_p();
                if (distanceSquaredToggled(q, cameraPosition, objectPosition) < 9216.0)
                {
                    float opacity = 1.0f;
                    if (0.0f < nt.timeOut && nt.timeOut < 0.5f)
                        opacity = static_cast<float>(q(1.0 - (q.e(0.5) - nt.timeOut).v / 0.5));
                    const bool creature = object.isClientObject && object.isCreature;
                    text.clear();
                    const bool playerObject = creature && object.hasPlayerObject;
                    if (playerObject)
                        appendPlayerFlags(text, object.player);
                    text.assign(object.name.begin(), object.name.end());       // the name replaces the flag prefix (is basic_string::assign)
                    if (creature)
                        postFormatCreatureFlags(text, object, playerObject, object.player, objectHandle);
                    // an object that is not a TangibleObject (vtable +0x70) gets opaque white and no faction icon
                    const bool tangible = object.isClientObject && object.isTangible;
                    const UIColor color = tangible ? host.findColorForObject(objectHandle, true) : UIColor::white;
                    UIImageStyle *const factionIcon = tangible ? getObjFactionIcon(object.pvpFaction) : nullptr;
                    renderTextAbove(objectHandle, camera, text, opacity, color, factionIcon, nullptr);
                }
            }
        }
        if (0.0f < nt.timeIn)
        {
            const float left = static_cast<float>(q(nt.timeIn - frameTime));
            nt.timeIn = (left <= 0.0f) ? 0.0f : left;
        }
        if (0.0f < nt.timeOut)
        {
            nt.timeOut = static_cast<float>(q(nt.timeOut - frameTime));
            if (nt.timeOut <= 0.0f)
            {
                s_objectNamesToDraw.erase(it++);
                continue;
            }
        }
        ++it;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// the box of the eight transformed corners.  The machine code evaluates each component as ((z * m2 + y * m1) + x * m0) + m3.
void CuiObjectTextManager::transformBox(Box &box, const Transform &transform)
{
    const Vector corner[8] = {
        Vector(box.min.x, box.min.y, box.min.z), Vector(box.max.x, box.min.y, box.min.z), Vector(box.max.x, box.max.y, box.min.z), Vector(box.min.x, box.max.y, box.min.z),
        Vector(box.max.x, box.min.y, box.max.z), Vector(box.min.x, box.min.y, box.max.z), Vector(box.min.x, box.max.y, box.max.z), Vector(box.max.x, box.max.y, box.max.z)
    };
    X87::Rounder q;
    Vector tMin(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector tMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    const Transform::matrix_t &m = transform.matrix;
    for (int i = 0; i < 8; ++i)
    {
        const Vector &c = corner[i];
        const Vector v((q.e(c.z) * m[0][2] + q.e(c.y) * m[0][1] + q.e(c.x) * m[0][0] + m[0][3]).toFloat(),
                       (q.e(c.z) * m[1][2] + q.e(c.y) * m[1][1] + q.e(c.x) * m[1][0] + m[1][3]).toFloat(),
                       (q.e(c.z) * m[2][2] + q.e(c.y) * m[2][1] + q.e(c.x) * m[2][0] + m[2][3]).toFloat());
        tMin.x = (tMin.x < v.x) ? tMin.x : v.x;
        tMin.y = (tMin.y < v.y) ? tMin.y : v.y;
        tMin.z = (tMin.z < v.z) ? tMin.z : v.z;
        tMax.x = (v.x < tMax.x) ? tMax.x : v.x;
        tMax.y = (v.y < tMax.y) ? tMax.y : v.y;
        tMax.z = (v.z < tMax.z) ? tMax.z : v.z;
    }
    box.min = tMin;
    box.max = tMax;
}

// no caller in the retail image.  The union of the transformed appearance boxes of the object and its children (the children of a creature only
// when they are client objects), at least the (-1, 1) box.
void CuiObjectTextManager::computeTransformedBoxExtent(ObjectHandle object, Box &box)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    struct Item { ObjectHandle object; Transform transform; };
    std::vector<Item> stack;
    Item first;
    first.object = object;
    stack.push_back(first);

    CuiOverlay::ObjectInfo rootInfo;
    host.describe(object, rootInfo);
    const bool rootIsCreature = rootInfo.isClientObject && rootInfo.isCreature;
    bool root = true;
    bool haveBox = false;
    Box grown;

    while (!stack.empty())
    {
        const Item current = stack.back();
        stack.pop_back();
        if (!current.object)
            continue;
        const int numChildren = host.getNumberOfChildObjects(current.object);
        for (int i = 0; i < numChildren; ++i)
        {
            const ObjectHandle child = host.getChildObject(current.object, i);
            if (!child)
                continue;
            CuiOverlay::ObjectInfo childInfo;
            host.describe(child, childInfo);
            if (!rootIsCreature || childInfo.isClientObject)
            {
                Item item;
                item.object = child;
                item.transform.multiply(current.transform, host.getTransformO2P(child));
                stack.push_back(item);
            }
        }

        CuiOverlay::AppearanceBox appearance;
        if (host.describeAppearanceBox(current.object, appearance) && appearance.hasAppearance)
        {
            bool use = false;
            if (appearance.isSkeletal)
                use = appearance.hasBox;
            else if (root || !(appearance.isFadingText || appearance.isRibbon || appearance.isParticleEffect))
                use = appearance.hasBox;
            if (use)
            {
                Box tmp;
                tmp.min = appearance.boxMin;
                tmp.max = appearance.boxMax;
                if (!tmp.isEmpty())
                {
                    transformBox(tmp, current.transform);
                    if (!haveBox)
                    {
                        grown = tmp;
                        haveBox = true;
                    }
                    else
                    {
                        grown.min = Vector(std::min(grown.min.x, tmp.min.x), std::min(grown.min.y, tmp.min.y), std::min(grown.min.z, tmp.min.z));
                        grown.max = Vector(std::max(grown.max.x, tmp.max.x), std::max(grown.max.y, tmp.max.y), std::max(grown.max.z, tmp.max.z));
                    }
                }
            }
        }
        root = false;
    }

    if (!haveBox)
    {
        grown.min = Vector(-1.0f, -1.0f, -1.0f);       // Vector::xyz111
        grown.max = Vector(1.0f, 1.0f, 1.0f);
    }
    box = grown;
}
