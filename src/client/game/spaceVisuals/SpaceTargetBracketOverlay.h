// SpaceTargetBracketOverlay.h -- the ship target indicator of the cockpit / turret cameras: a bracket around the look-at target (or around every ship of the
// tangible object list when "showTargetStatusForAllShips" is set), a smaller bracket around the targeted component of the look-at target, an extra white bracket
// around the ship a space conversation points at, and an arrow at the screen border towards a look-at target that is off screen.
//
//
// The vertex writers are split into pure functions over plain Vertex records (writeLines / writeTriangles / writeArrowFill / writeArrowOutline); draw() copies the
// records into the dynamic vertex buffer through the VertexBufferWriteIterator exactly as the original writes them (position x, y, 1; ooz 1; colour 0).
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_SPACETARGETBRACKETOVERLAY_H
#define SWG_CLIENT_GAME_SPACEVISUALS_SPACETARGETBRACKETOVERLAY_H

#include "NetworkId.h"

#include <cstdint>
#include <vector>

class Camera;
class Object;
class Rectangle2d;
class Vector;
class Vector2d;

class SpaceTargetBracketOverlay
{
public:
    // the element of the bracket vector (0x14 bytes in the original)
    struct Bracket
    {
        float x;           // +0x00 screen x of the centre
        float y;           // +0x04 screen y
        float size;        // +0x08 half the width (the screen radius, clamped to 10 .. 100, + 5 for the conversation target)
        uint32_t color;    // +0x0c
        bool active;       // +0x10 the look-at target (the blinking bracket with the filled corners)
    };

    // one vertex as the writers produce it (the original writes the same four fields through the iterator)
    struct Vertex
    {
        float x;
        float y;
        float z;           // always 1
        float ooz;         // always 1
        uint32_t color;
    };

    // the colours
    static const uint32_t cms_white = 0xc0ffffffu;        // the conversation target, the blink colour
    static const uint32_t cms_yellow = 0xc0ffff00u;       // the targeted component
    static const uint32_t cms_red = 0xc0ff0000u;          // an enemy
    static const uint32_t cms_purple = 0xc0a000a0u;       // the group leader
    static const uint32_t cms_orange = 0xc0ff8000u;       // an enemy that is a group mission critical object
    static const uint32_t cms_green = 0xc000ff00u;        // a group member
    static const uint32_t cms_cyan = 0xc000ffffu;         // a group mission critical object
    static const uint32_t cms_blue = 0xc00000ffu;         // any other object
    static const uint32_t cms_fillAlphaDelta = 0x80000000u;   // subtracted from the colour of the filled shapes

    // ---- life cycle -------------------------------------------------------------------------------------------------------------------------------------------
    static void install();
    static void remove();
    static bool isInstalled();

    SpaceTargetBracketOverlay();
    ~SpaceTargetBracketOverlay();
    void draw() const;

    static void alter(float elapsedTime);
    static bool getShowTargetStatusForAllShips();
    static void setShowTargetStatusForAllShips(bool show);
    static void setTargetId(const NetworkId &id);
    static const NetworkId &getTargetId();
    static bool isDisabled();
    static void setDisabled(bool disabled);

    // ---- the pure parts ---------------------------------------------------------------------------------------------------------------------------------------
    static int getNumberOfLineVertices(const Bracket &bracket);      // 40 for the active bracket, 16 otherwise
    static int getNumberOfTriangleVertices();
    // the length of the decorations of the active bracket: size * 0.33 clamped to 10 .. 20 (the line length is size * 0.33 unclamped)
    static float getDecorationSize(float size);
    // the blink fraction: phase ? timer / period : (period - timer) / period (0 when the period is 0)
    static float getBlinkFraction();
    // the colour of the active outline: PackedArgb::linearInterpolate(color, white, getBlinkFraction)
    static uint32_t getBlinkColor(uint32_t color);
    static int writeLines(const Bracket &bracket, Vertex *out);      // getNumberOfLineVertices(bracket) vertices
    static int writeTriangles(const Bracket &bracket, Vertex *out);  // 12 vertices
    // the record of once the projection succeeded: the screen radius clamped to 10 .. 100 plus 5 when `enlarged`
    static Bracket makeBracket(float screenX, float screenY, float screenRadius, uint32_t color, bool active, bool enlarged);
    // the head: the point moved along the ray from `center` onto the rectangle (x first, then y)
    static void clipToRectangle(const Rectangle2d &rectangle, const Vector2d &center, float &x, float &y);
    static void writeArrowFill(float x, float y, float size, uint32_t color, Vertex out[4]);       // triangle fan, half width size * 0.75
    static void writeArrowOutline(float x, float y, float size, uint32_t color, Vertex out[8]);    // line list in the blink colour

    // on decided predicates: enemy (TangibleObject::isEnemyFlagSet), group mission critical object (CreatureObject on the
    // player), the leader / a member of the player's group (GroupObject)
    struct ColorInputs
    {
        bool hasPlayer;
        bool isEnemy;
        bool isMissionCritical;
        bool isGroupLeader;
        bool isGroupMember;
    };
    static uint32_t selectColor(const ColorInputs &inputs);

    // ---- the world parts (the real objects) ------------------------------------------------------------------------------------------------------------------
    static uint32_t computeColor(const Object &object);
    static void addBracket(const Camera &camera, const Vector &position_w, float radius, uint32_t color, bool active, bool enlarged,
                           std::vector<Bracket> &brackets);
    static void addObjectBrackets(const Camera &camera, Object *object, std::vector<Bracket> &brackets);
    static void collectBrackets(const Camera &camera, std::vector<Bracket> &brackets);
    static void drawOffScreenArrow(const Rectangle2d &rectangle, const Vector2d &center, float x, float y, uint32_t color, float size);

    // ---- test support -----------------------------------------------------------------------------------------------------------------------------------------
    static void setBlinkState(float period, float timer, bool phase);
    static void getBlinkState(float &period, float &timer, bool &phase);
    static const std::vector<Bracket> &getLastBrackets();
    // the last off-screen arrow drawOffScreenArrow made (the clipped head, the colour, the size) and how many arrows were drawn since the last clear
    struct Arrow
    {
        float x;
        float y;
        uint32_t color;
        float size;
        int count;
    };
    static const Arrow &getLastArrow();
    static void clearLastArrow();
};

#endif
