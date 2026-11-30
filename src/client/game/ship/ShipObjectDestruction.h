// ShipObjectDestruction.h -- the timed destruction sequence of a ship whose client data file has a destruction sequence (DSEF: the capital ships, the
// stations, the big transports).  ShipObject::startShipDestructionSequence creates one (sizeof 0xf0) instead of breaking the
// ship apart at once; the object follows the ship, plays the ambient sounds of the sequence around it, cuts the hull along the breakpoint planes of the
// client data file one after the other (each plane counts down its own time, explosions play along the plane on the hull and on every child object meanwhile),
// re-cuts the pieces with random planes, and ends with the finale effect over the box of all pieces (alter returns AlterResult::cms_kill).
//
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECTDESTRUCTION_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECTDESTRUCTION_H

#include "DynamicDebrisObject.h"
#include "Object.h"
#include "Plane.h"
#include "ShipObject.h"
#include "Vector.h"
#include "Watcher.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AxialBox;
class CellProperty;
class ClientDataFile;
class ClientEffectTemplate;
class DestructionSequence;
class SoundId;
class Transform;

class ShipObjectDestruction : public Object
{
public:
    // ---- the install part (ship library, ShipObjectDestruction.cpp) ------------------------------------------------------------------------------------
    static void install();    // registers the five DebugFlags of "ClientGame/ShipObjectDestruction"
    static void remove();     // exit chain "ShipObjectDestruction::remove"

    static bool getShowSplitExplosion();        // destructShowSplitExplosion
    static bool getPlayAmbientLoop();           // destructPlayAmbientLoop  (default true; read by no code of this build)
    static bool getPlaySequenceExplosion();     // destructPlaySequenceExplosion
    static bool getShowDebugExplosionLines();   // destructShowDebugExplosionLines  (read by no code of this build)
    static bool getRandomizePlanes();           // destructRandomizePlanes
    static void setRandomizePlanes(bool b);     // (tests: the debug flag)
    static void setPlaySequenceExplosion(bool b);
    static void setShowSplitExplosion(bool b);

    // ---- the sequence (space combat library, ShipObjectDestructionSequence.cpp) -------------------------------------------------------------------------

    // one cutting plane of a piece (0x24 bytes, the element of DestructionPiece's vector): the plane in the piece's space, the time until the cut, the
    // countdown of the explosions along the plane and their period (a fraction of the time left)
    struct TimedPlane
    {
        Plane plane;                         // +0x00
        float timeLeft;                      // +0x10
        float timeTotal;                     // +0x14
        float explosionTimer;                // +0x18
        float explosionPeriod;               // +0x1c
        ShipObjectDestruction *owner;        // +0x20

        void resetExplosionTimer(float minimumDelay, float maximumDelay);
        bool playSequenceExplosions(Object &object);                        // the object and each child object
        bool playSequenceExplosion(Object &object, const Plane &objectPlane);
    };

    // a piece that still has planes to be cut along (0x18 bytes: a Watcher<Object>, the planes, the owner)
    class DestructionPiece
    {
    public:
        DestructionPiece(ShipObjectDestruction *owner, Object *object);
        ~DestructionPiece();
        Object *getObject() const { return m_object.getPointer(); }
        int getNumberOfPlanes() const { return static_cast<int>(m_planes.size()); }
        const std::vector<TimedPlane> &getPlanes() const { return m_planes; }
        std::vector<TimedPlane> &getPlanes() { return m_planes; }
        ShipObjectDestruction *getOwner() const { return m_owner; }

        // a plane cut after `time` seconds (kept in [0.1, 20]).  The original resizes the vector with an element whose last five floats it never
        // initialises, so explosionTimer / explosionPeriod hold what the caller's stack held there: the caller passes those two values (see the callers)
        void addPlane(const Plane &plane, float time, float leftoverExplosionTimer, float leftoverExplosionPeriod);
        // the planes of `source` from `startIndex` on, the explosion periods made relative to this piece's size, the planes the piece does not reach
        // dropped and the first one turned by up to pi / 20 both ways
        void copyPlanes(const DestructionPiece &source, unsigned int startIndex);
        // the first plane counts down; at 0 the object is cut (false, `front` / `back` the pieces), else the explosions play when their timer ran
        // out (true).  False also without an object or without planes.
        bool update(float elapsedTime, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float rollRate, float pitchRate);
        // the cut along `plane`
        bool split(Object &object, const Plane &plane, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float rollRate, float pitchRate);

    private:
        DestructionPiece(const DestructionPiece &) = delete;
        DestructionPiece &operator=(const DestructionPiece &) = delete;

        Watcher<Object> m_object;                 // +0x00
        std::vector<TimedPlane> m_planes;         // +0x08
        ShipObjectDestruction *m_owner;           // +0x14
    };

    // the seams the sequence reaches the world through (production defaults: Game::getCamera, ClientEffectTemplate::createClientEffect
    // followed by ClientEffect::setUniformScale, execute and delete); tests install recorders
    struct Hooks
    {
        Object *(*getCamera)();
        void (*playEffectAt)(const ClientEffectTemplate &effectTemplate, const CellProperty *cell, const Vector &position_p, const Vector &up_p, float scale);
        void (*playEffectOn)(const ClientEffectTemplate &effectTemplate, Object &object, const Transform &transform_o, float scale);
    };
    static Hooks &hooks();
    static void resetHooks();

    // the pure arithmetic parts, for tests (each reproduces the evaluation order and the float stores of the original)
    struct Math
    {
        // a random plane through the box of the object; `point` (if given) gets the random point the plane runs through (the floats the original leaves on its stack)
        static Plane randomPlane(const AxialBox &box, Vector *point = 0);
        // up to the collision: the line across the object through the plane's point nearest the box center, turned by 2 pi * the time left
        // fraction, then the end turned a random 0.9 pi .. 1.1 pi further; swapped when it runs away from the camera.  Object space.
        static void explosionLine(const TimedPlane &timedPlane, const AxialBox &box, const Plane &plane, const Transform &object_o2w, const Transform &camera_o2w,
                                  Vector &start_o, Vector &end_o);
        static Transform hitTransform(const Vector &point_o, const Vector &normal_o);                       // after a hit
        // the motion of the two pieces of a cut
        static void splitMotion(const Vector &velocity, const Vector &spinRates, const Vector &planeNormal, const Vector &planeNormal_w, float radius,
                                Vector &frontVelocity, Vector &frontSpin, Vector &backVelocity, Vector &backSpin);
        static Vector splitCenter(const AxialBox &frontBox, const AxialBox &backBox);                         // the split effect
        static float boxRadius(const AxialBox &box);   // |(max - min) / 2| as the cut stores it ((z*z + x*x) + y*y, square root)
    };

    // a random entry of the sequence explosions; `scale` the size over its nominal size (1 without one).  NULL without a sequence / entries.
    static const ClientEffectTemplate *getRandomSequenceExplosion(const DestructionSequence *sequence, float radius, float &scale);

    ShipObjectDestruction(ShipObject &ship, float severity);   // the severity is not read
    virtual ~ShipObjectDestruction();
    virtual float alter(float elapsedTime);

    const DestructionSequence *getDestructionSequence() const;
    float getRadius() const { return m_radius; }
    const ClientEffectTemplate *getRandomSequenceExplosion(float radius, float &scale) const;

    // inspection (tests)
    ShipObject *getShip() const { return m_ship.getPointer(); }
    const std::vector<DestructionPiece *> &getPieces() const { return m_pieces; }
    const std::vector<Watcher<DynamicDebrisObject> > &getDebris() const { return m_debris; }
    int getNumberOfAmbientSounds() const;
    float getFinaleTimer() const { return m_finaleTimer; }
    float getMinimumPieceRadius() const { return m_minimumPieceRadius; }
    const Vector &getCenter() const { return m_center; }
    float getRollRate() const { return m_rollRate; }
    float getPitchRate() const { return m_pitchRate; }
    static const Vector &getDebugLineStart();   // written, read by no code of this build
    static const Vector &getDebugLineEnd();
    static const Vector &getDebugHitPoint();

private:
    ShipObjectDestruction(const ShipObjectDestruction &) = delete;
    ShipObjectDestruction &operator=(const ShipObjectDestruction &) = delete;

    void pushPieces(Object &splitObject);

    Watcher<ShipObject> m_ship;                                   // +0xa0
    std::vector<DestructionPiece *> m_pieces;                     // +0xa8
    float m_minimumPieceRadius;                                   // +0xb4
    std::vector<SoundId> m_ambientSounds;                         // +0xb8 (SoundId is complete where the members are used)
    std::vector<Watcher<DynamicDebrisObject> > m_debris;          // +0xc4
    float m_finaleTimer;                                          // +0xd0
    float m_radius;                                               // +0xd4
    Vector m_center;                                              // +0xd8
    float m_rollRate;                                             // +0xe4
    float m_pitchRate;                                            // +0xe8
    const ClientDataFile *m_clientDataFile;                       // +0xec
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipObjectDestruction::TimedPlane) == 0x24, "TimedPlane is the 0x24 byte element of the original's vector (its code divides the byte size by 0x24)");

#endif
