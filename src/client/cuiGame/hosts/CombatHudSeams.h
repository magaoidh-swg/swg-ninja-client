// CombatHudSeams.h -- the target bracket seams of SwgCuiAllTargets (names, brackets and accuracy over the heads of the targets) bound to the reconstructed world, and the
// target accuracy estimate of the ground reticle.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_COMBATHUDSEAMS_H
#define SWG_CLIENT_CUIGAME_HOSTS_COMBATHUDSEAMS_H

class Camera;
class CreatureObject;
class Object;
class WeaponObject;

namespace CombatHudSeams
{
    // The hit chance (0 .. 1) of `shooter` against `target` at `distance` metres (negative distances count as 0): 0.35, +0.25 while aiming (state 3), + the value of the
    // shooter's weapon at that range (hundredths of a percent as an integer), + the posture / movement modifier of the shooter and of the target, clamped
    // to 0 .. 1.  false when the shooter has no controller or its weapon has no value at that range (accuracy is not written in the first case).
    bool getTargetAccuracy(const CreatureObject &shooter, const Object *target, float distance, float &accuracy);
    // the same with the weapon named (reads it with from the shooter); a null weapon is a shooter without one
    bool getTargetAccuracy(const CreatureObject &shooter, const WeaponObject *weapon, const Object *target, float distance, float &accuracy);

    // the modifier tables (nine floats each): the shooter with a ranged weapon and otherwise, the target with a ranged weapon of the
    // shooter and otherwise
    extern const float kShooterRanged[9];
    extern const float kShooterOther[9];
    extern const float kTargetRanged[9];
    extern const float kTargetOther[9];
    // for a posture (CreatureObject +0x3d4), whether the creature runs (its speed is above its walk speed) and whether it moves at all
    float postureModifier(unsigned char posture, const float *table, bool running, bool moving);

    // test support: the camera the seams use instead of the current camera of the ground scene (null = the scene's)
    void setCameraForTest(const Camera *camera);

    // binds every CombatHud::Services entry of the target brackets that nobody bound before (entries a caller installed earlier are kept)
    void install();
}

#endif
