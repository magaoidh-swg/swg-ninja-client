// MovementTable.h -- per-creature movement data table: posture -> {stationary / slow / fast locomotion, movement / acceleration / turn scales,
// can-see height modifier}, plus the global per-state speed limits and movement rate modifiers.
//
//
// Differences from the original (all deliberate)
//   * the original reads the (uninitialised) header node of the map when a posture is missing from the table in getPostureSpeed /
//     getCanSeeHeightMod / hasMovingLocomotion / getSlow- and getFastMoveRate; here a missing posture behaves as "invalid" (kInvalid / 1.0 / false / 0.0).
//   * a locomotion code outside 0..21 in a table row (the original indexes memory behind the object) is a Fatal here.
#ifndef SWG_SHARED_OBJECTDYNAMICS_MOVEMENTTABLE_H
#define SWG_SHARED_OBJECTDYNAMICS_MOVEMENTTABLE_H

#include <cstdint>
#include <map>
#include <string>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MovementTable
{
public:
    enum eLocomotionSpeed { kInvalid = -1, kStationary = 0, kSlow = 1, kFast = 2 };

    static const int NumberOfPostures = 15;
    static const int NumberOfLocomotions = 22;
    static const int NumberOfStates = 34;

    static void install(const std::string &stateFileName);
    static bool isInstalled();
    static void remove();                                     // reconstruction helper (the original never uninstalls)
    // test / diagnostics access to the global tables
    static int getStateMoveLimit(int state);                  // [state]
    static bool getStateRateModifier(int state, float &modifier);   // lookup

    MovementTable(const std::string &fileName, const std::string &templateName);
    virtual ~MovementTable();

    eLocomotionSpeed getLocomotionData(int locomotion, signed char &o_posture) const;
    eLocomotionSpeed getPostureSpeed(int posture, int locomotion) const;
    int getLocomotion(int posture, uint64_t states, eLocomotionSpeed speed) const;
    void getAllLocomotions(int posture, uint64_t states, int &fastLocomotion, int &slowLocomotion, int &stationaryLocomotion) const;
    bool getRates(int posture, float &moveScale, float &accelScale, float &turnScale) const;
    bool hasMovingLocomotion(int posture, uint64_t states) const;
    float getSlowMoveRate(int posture, uint64_t states) const;
    float getFastMoveRate(int posture, uint64_t states) const;
    void getAllMovementRateScales(int posture, uint64_t states, float &slowMoveRateScale, float &fastMoveRateScale,
                                  float &accelerationScale, float &turnScale) const;
    float getCanSeeHeightMod(int posture, uint64_t states) const;                                    // ret 0xc: the states argument is unused
    static float getMovementRateModifierForStates(uint64_t states);
    static eLocomotionSpeed adjustSpeedForStates(eLocomotionSpeed speed, uint64_t states);
    static void adjustTwoSpeedsForStates(uint64_t states, int &speed1, int &speed2);

    struct Rates
    {
        signed char stationary;   // +0x14 in the map node
        signed char slow;         // +0x15
        signed char fast;         // +0x16
        float move;               // +0x18
        float accel;              // +0x1c
        float turn;               // +0x20
        float canSeeHeightMod;    // +0x24
    };
    // postures present in the table (reconstruction accessor for tests)
    const std::map<signed char, Rates> &getPostures() const { return *m_postures; }

private:
    MovementTable();
    MovementTable(const MovementTable &);
    MovementTable &operator=(const MovementTable &);

    const Rates *findRates(int posture) const;

    std::map<signed char, Rates> *m_postures;           // +4
    signed char m_locomotionPostures[NumberOfLocomotions];   // +8
};

SWG_ORIGINAL_LAYOUT(sizeof(MovementTable) == 0x20, "MovementTable is 0x20 bytes (vptr, map pointer, 22 locomotion postures)");

#endif
