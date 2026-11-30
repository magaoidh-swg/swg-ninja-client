// CuiObjectTextManager.h -- the names (and flags, guild, title ...) drawn over the heads of objects.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIOBJECTTEXTMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIOBJECTTEXTMANAGER_H

#include "CuiOverlayHost.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <map>
#include <vector>

class UIPage;
class UIImageStyle;

class CuiObjectTextManager
{
public:
    typedef CuiOverlay::ObjectHandle ObjectHandle;

    // map nodes: HeadFramePair (value at node +0x20, node 0x48 bytes) and NameTime (value at node +0x20, node 0x30 bytes)
    struct HeadFramePair
    {
        HeadFramePair() : pos(), time(0.0f), offset(0), lastFrameOffset(0), maxY(100000), lastFrameMaxY(100000), canSee(false), canSeeChecked(false), canSeeTimeFactor(1.0f) {}
        HeadFramePair(const ::Vector &p, float t) : pos(p), time(t), offset(0), lastFrameOffset(0), maxY(100000), lastFrameMaxY(100000), canSee(false), canSeeChecked(false), canSeeTimeFactor(1.0f) {}
        ::Vector pos;                // +0x20
        float time;              // +0x2c
        int offset;              // +0x30
        int lastFrameOffset;     // +0x34
        int maxY;                // +0x38
        int lastFrameMaxY;       // +0x3c
        bool canSee;             // +0x40
        bool canSeeChecked;      // +0x41
        float canSeeTimeFactor;  // +0x44
    };

    struct NameTime
    {
        NameTime() : timeIn(0.0f), timeOut(0.0f), nameWidgetOffset(0) {}
        float timeIn;            // +0x20
        float timeOut;           // +0x24
        int nameWidgetOffset;    // +0x28
    };

    // the box (BoxExtent): min at +0x1c, max at +0x28 of the original object
    struct Box
    {
        Box() : min(), max() {}
        ::Vector min, max;
        bool isEmpty() const { return min.x > max.x || min.y > max.y || min.z > max.z; }
    };

    // ---- life cycle ------------------------------------------------------------------------------------------------------------------------------
    // The original takes the root page of UIManager::gUIManager (created on first use); a null root here means that page.
    static void install(UIPage *root = nullptr);
    static void remove();
    static void reset();
    static bool isInstalled();
    static void update();                    // Game::getElapsedTime, then CuiGameColorManager::update(Clock::frameTime)

    // ---- head points -----------------------------------------------------------------------------------------------------------------------------
    static ::Vector computeCurHeadPoint_o(ObjectHandle object);
    static ::Vector getCurrentObjectHeadPoint_o(ObjectHandle object);
    static int getObjectHeadPointOffset(int64_t id, int *lastFrameOffset);
    static void setObjectHeadPointOffset(int64_t id, int offset);
    static int getObjectHeadPointMaxY(int64_t id, int *lastFrameMaxY);
    static void setObjectHeadPointMaxY(int64_t id, int maxY);
    // the screen point above the head (offset * 1.05 world units); false when the point is not on screen
    static bool getObjectHeadPoint(ObjectHandle object, ObjectHandle camera, float offset, long &x, long &y);

    // ---- who can be seen -------------------------------------------------------------------------------------------------------------------------
    static bool canSeeInternal(const ::Vector &sourcePos, ObjectHandle sourceCell, ObjectHandle target, float &timeFactor);
    static bool canSee(const ::Vector &sourcePos, ObjectHandle sourceCell, ObjectHandle target, float &timeFactor);
    static bool canSee(ObjectHandle target, float &timeFactor);                                                          // the camera of Game

    // ---- the toggled names ---------------------------------------------------------------------------------------------------------------------
    static bool setNameRender(ObjectHandle object, bool value, float timeIn, float timeOut, bool overrideInfiniteTimeout);
    static bool toggleNameRender(ObjectHandle object, float timeOut, bool overrideInfiniteTimeout);

    // ---- drawing ---------------------------------------------------------------------------------------------------------------------------------
    static void drawObjectLabels(ObjectHandle camera);
    // the guild, faction rank, title and privilege lines appended after a creature's name
    static void postFormatCreatureFlags(Unicode::String &text, const CuiOverlay::ObjectInfo &creature, bool hasPlayerObject, const CuiOverlay::PlayerInfo &player, ObjectHandle creatureHandle);
    static void renderTextAbove(ObjectHandle object, ObjectHandle camera, const Unicode::String &text, float opacity, const UIColor &color, UIImageStyle *imageStyle, UIImageStyle *imageStyle2);
    static UIImageStyle *getObjFactionIcon(uint32_t pvpFaction);                                                      // the tangible's faction
    static UIImageStyle *getGroupIcon();

    // ---- boxes -----------------------------------------------------------------------------------------------------------------------------------
    static void transformBox(Box &box, const Transform &transform);
    static void computeBestFitBoxExtent(const CuiOverlay::ObjectExtentInfo &info, Box &box);
    static void computeTransformedBoxExtent(ObjectHandle object, Box &box);

    static const std::map<int64_t, NameTime> &getNameMap();                // test access
    static const std::map<int64_t, HeadFramePair> &getHeadMap();           // test access
    static void setFactionIconForTest(uint32_t crc, UIImageStyle *style);  // test access
};

#endif
