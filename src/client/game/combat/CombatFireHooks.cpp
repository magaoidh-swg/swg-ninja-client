// CombatFireHooks.cpp -- see CombatFireHooks.h.
#include "CombatFireHooks.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "AnimationNotification.h"
#include "AppearanceTemplateList.h"
#include "CachedNetworkId.h"
#include "CallbackAnimationNotification.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientObject.h"
#include "ClientWeaponObjectTemplate.h"
#include "ClientWorld.h"
#include "CloneWeaponActionTemplate.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "FireProjectileAction.h"
#include "FireProjectileActionTemplate.h"
#include "FireSetupActionTemplate.h"
#include "MemoryBlockManagedObject.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PlaySkeletalAnimationAction.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "PlaybackScript.h"
#include "Projectile.h"
#include "Random.h"
#include "RenderWorld.h"
#include "SkeletalAnimation.h"
#include "SkeletalAppearance2.h"
#include "Skeleton.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "Transform.h"
#include "WaitForBoltActionTemplate.h"
#include "World.h"
#include "WatcherAction.h"
#include "WeaponObject.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    bool s_allowShootingDeadTarget = true;            // ConfigClientGame allowShootingDeadTarget, default true

    const Tag TAG_AWPN = TAG(A, W, P, N);
    const Tag TAG_PTRL = TAG(P, T, R, L);
    const Tag TAG_DAMG = TAG(D, A, M, G);
    const Tag TAG_DDFS = TAG(D, D, F, S);             // the defender defense, also
    const Tag TAG_DMAP = TAG(D, M, A, P);
    const Tag TAG_PNAM = TAG(P, N, A, M);             // 0x504e414d
    const Tag TAG_PVEL = TAG(P, V, E, L);             // 0x5056454c
    const Tag TAG_DHAC = TAG(D, H, A, C);             // 0x44484143: the defender's hit reaction action
    const Tag TAG_DMAC = TAG(D, M, A, C);             // 0x444d4143: the defender's miss reaction action
    const Tag TAG_DEPS = TAG(D, E, P, S);             // 0x44455053: the posture the server set
    const Tag TAG_NONE = TAG(N, O, N, E);             // 0x4e4f4e45

    const int    cs_muzzleHardpointCount = 5;
    const char  *const cs_muzzleHardpointNames[cs_muzzleHardpointCount] = { "muzzle", "muzzle2", "muzzle3", "muzzle4", "whp1" };
    const float  cs_aimRange = 128.0f;                // 0x43000000: the ray through the hit point is extended to this length
    const float  cs_minimumLifetime = 0.1f;           // 0x3dcccccd

    inline Vector vectorOf(const float *p) { return Vector(p[0], p[1], p[2]); }

    Object *getEmitterObject(const FireProjectileActionTemplate &t, PlaybackScript &script)
    {
        return script.getActor(t.getEmittingActorIndex());
    }

    Object *getWeaponObject(PlaybackScript &script)
    {
        return script.getObjectVariable(TAG_AWPN);
    }

    const ClientWeaponObjectTemplate *weaponTemplateOf(Object *weapon)
    {
        return weapon ? dynamic_cast<const ClientWeaponObjectTemplate *>(weapon->getObjectTemplate()) : nullptr;
    }

    void playEffect(const ClientEffectTemplate *effectTemplate, Object *object, const CrcLowerString &hardpoint)
    {
        ClientEffect *const effect = effectTemplate->createClientEffect(object, hardpoint);
        effect->execute();
        delete effect;
    }

    // the world position of a hardpoint of an object's appearance
    bool getHardpointPosition(Object &object, const CrcString &hardpointName, Vector &position_w)
    {
        Appearance *const appearance = object.getAppearance();
        if (!appearance)
            return false;
        Transform hardpointTransform;
        if (!appearance->findHardpoint(hardpointName, hardpointTransform))                         // vtable +0x38
            return false;
        position_w = object.rotateTranslate_o2w(hardpointTransform.getPosition_p());
        return true;
    }

    // the display skeleton of a skeletal appearance
    Skeleton *getSkeleton(Object &object)
    {
        Appearance *const appearance = object.getAppearance();
        if (!appearance)
            return nullptr;
        SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(appearance);
        return skeletal ? skeletal->getDisplayLodSkeleton() : nullptr;
    }

    // where the projectile flies to: a random joint of a skeletal target (extended to 128 m along the line from the start), else the target's appearance centre
    bool getEndPosition(Object &target, const Vector &startPosition_w, Vector &endPosition_w)
    {
        Skeleton *const skeleton = getSkeleton(target);
        if (!skeleton)
        {
            endPosition_w = target.getAppearance() ? target.getAppearanceSphereCenter_w() : target.getTransform_o2w().getPosition_p();
            return true;
        }
        const int transformCount = skeleton->getTransformCount();
        if (transformCount < 1)
            return false;
        const int index = Random::random() % transformCount;
        // skeleton joint to root, composed with the target's object to world
        Transform jointToWorld;
        jointToWorld.multiply(target.getTransform_o2w(), skeleton->getJointToRootTransformArray()[index]);
        endPosition_w = jointToWorld.getPosition_p();
        Vector direction(endPosition_w.x - startPosition_w.x, endPosition_w.y - startPosition_w.y, endPosition_w.z - startPosition_w.z);
        direction.normalize();
        endPosition_w = Vector(direction.x * cs_aimRange + startPosition_w.x, direction.y * cs_aimRange + startPosition_w.y, direction.z * cs_aimRange + startPosition_w.z);
        return true;
    }

    // the projectile starts at start_w in startCell looking at end_w; its orientation is built from the direction and the world up axis
    void setProjectileTransform(Projectile &projectile, const CellProperty *startCell, const Vector &startPosition_w, const Vector &endPosition_w)
    {
        Vector start = startPosition_w;
        Vector end = endPosition_w;
        if (startCell != CellProperty::getWorldCellProperty())
        {
            const Transform &cellToWorld = startCell->getOwner().getTransform_o2w();
            start = cellToWorld.rotateTranslate_p2l(startPosition_w);
            end = cellToWorld.rotateTranslate_p2l(endPosition_w);
        }
        Vector k(end.x - start.x, end.y - start.y, end.z - start.z);
        k.normalize();
        const Vector up = Vector::unitY;
        Vector i(k.z * up.y - k.y * up.z, up.z * k.x - k.z * up.x, k.y * up.x - up.y * k.x);
        i.normalize();
        const Vector j(i.z * k.y - i.y * k.z, k.z * i.x - i.z * k.x, i.y * k.x - k.y * i.x);

        projectile.setParentCell(const_cast<CellProperty *>(startCell));                              // vtable +0x34
        CellProperty::setPortalTransitionsEnabled(false);
        Transform transform;
        transform.setLocalFrameIJK_p(i, j, k);
        transform.setPosition_p(start);
        projectile.setTransform_o2p(transform);                                                        // rotationChanged + positionChanged (vtable +0x54 / +0x50)
        CellProperty::setPortalTransitionsEnabled(true);
    }

    // speed from the script's projectile velocity variable (1.0 when unset), lifetime = the flight length / speed (0.1 s for a zero length flight)
    void setProjectileVelocityAndLifetime(const FireProjectileActionTemplate &t, PlaybackScript &script, Projectile &projectile, const Vector &start_w, const Vector &end_w)
    {
        float speed = 1.0f;
        script.getFloatVariable(t.getProjectileVelocityVariable(), speed);
        projectile.setSpeed(speed);
        const float distance = std::sqrt((end_w.x - start_w.x) * (end_w.x - start_w.x) + (end_w.y - start_w.y) * (end_w.y - start_w.y) + (end_w.z - start_w.z) * (end_w.z - start_w.z));
        if (distance <= 0.0f)
            projectile.setExpirationTime(cs_minimumLifetime);
        else
            projectile.setExpirationTime(distance / speed);
    }

    // the weapon's fire effect at the muzzle hardpoint
    void createFireClientEvent(const FireProjectileActionTemplate &t, PlaybackScript &script)
    {
        Object *const emitter = getEmitterObject(t, script);
        if (!emitter)
            return;
        Object *const weapon = getWeaponObject(script);
        const WeaponObject *const weaponObject = dynamic_cast<const WeaponObject *>(weapon);
        const ClientWeaponObjectTemplate *const weaponTemplate = weaponObject ? weaponTemplateOf(weapon) : nullptr;
        if (!weaponTemplate)
            return;
        if (const ClientEffectTemplate *const fireEffect = weaponTemplate->getFireClientEffectTemplate())      // +0x46c
        {
            const int muzzleIndex = t.getMuzzleIndex();
            if (muzzleIndex >= 0 && muzzleIndex < cs_muzzleHardpointCount)
                playEffect(fireEffect, emitter, CrcLowerString(cs_muzzleHardpointNames[muzzleIndex]));
        }
    }

    // ---- FireSetupActionTemplate helpers -------------------------------------------------------------------------------------------------------------------

    int getIntOrZero(PlaybackScript &script, Tag tag)
    {
        int value = 0;
        script.getIntVariable(tag, value);
        return value;
    }

    std::string shotMessageName(bool hasUnderscore, int shotNumber, int muzzleIndex)
    {
        char buffer[32];
        if (hasUnderscore)
            std::snprintf(buffer, sizeof(buffer), "fire%d_%d", shotNumber, muzzleIndex + 1);          // s_fire_d__d_01880340
        else
            std::snprintf(buffer, sizeof(buffer), "fire%d", shotNumber);                                // s_fire_d_01880338
        return std::string(buffer);
    }

    // a new thread with a FireProjectileAction (animation message `messageName`) built from `shotTemplate`; the template reference moves to the action
    void addFireProjectileAction(PlaybackScript &script, int thread, FireProjectileActionTemplate *shotTemplate, CallbackAnimationNotification *notification, const std::string &messageName)
    {
        shotTemplate->fetch();
        PlaybackAction *const action = shotTemplate->createFireProjectileAction(notification, messageName.c_str());       // vtable slot 4
        script.addAction(thread, action);
        shotTemplate->release();
    }

    void addPlaybackAction(PlaybackScript &script, int thread, PlaybackActionTemplate *actionTemplate)
    {
        actionTemplate->fetch();
        script.addAction(thread, actionTemplate->createPlaybackAction());
        actionTemplate->release();
    }

    // a shot that hits: fire a tracking projectile, wait for it (WatcherAction), then the defender plays its hit reaction and takes the posture
    void addHitShot(const FireSetupActionTemplate &t, PlaybackScript &script, bool hasUnderscore, int shotNumber, int muzzleIndex, CallbackAnimationNotification *notification)
    {
        const int thread = script.addThread();
        const int attacker = t.getAttackerActorIndex();
        const int defender = t.getDefenderActorIndex();
        const std::string name = shotMessageName(hasUnderscore, shotNumber, muzzleIndex);
        const int watcherActionIndex = script.getActionCount(thread) + 1;
        addFireProjectileAction(script, thread,
                                new FireProjectileActionTemplate(true, attacker, muzzleIndex, TAG_PNAM, TAG_PVEL, defender, watcherActionIndex, thread, t.getTargetMode(), false),
                                notification, name);
        script.addAction(thread, new WatcherAction);
        addPlaybackAction(script, thread, new PlaySkeletalAnimationActionTemplate(defender, TAG_DHAC, true, TAG_DEPS));
    }

    // a shot that misses (or hits something that is not the defender, depending on the target mode)
    void addMissShot(const FireSetupActionTemplate &t, PlaybackScript &script, bool hasUnderscore, int shotNumber, int muzzleIndex, bool defenderDodges, CallbackAnimationNotification *notification)
    {
        const int thread = script.addThread();
        const int attacker = t.getAttackerActorIndex();
        const int defender = t.getDefenderActorIndex();
        const std::string name = shotMessageName(hasUnderscore, shotNumber, muzzleIndex);
        const int targetMode = t.getTargetMode();
        if (targetMode == 0)
        {
            FireProjectileActionTemplate *const shot = new FireProjectileActionTemplate(false, attacker, muzzleIndex, TAG_PNAM, TAG_PVEL, defender, -1, thread, targetMode, false);
            if (defenderDodges)
                addPlaybackAction(script, thread, new PlaySkeletalAnimationActionTemplate(defender, TAG_DMAC, false, TAG_NONE));
            addFireProjectileAction(script, thread, shot, notification, name);
        }
        else if (targetMode > 2 && targetMode < 5)
        {
            // the shot is reflected: the attacker fires, the bolt is waited for, and the defender fires back at the attacker (muzzle 4, "whp1")
            FireProjectileActionTemplate *const out = new FireProjectileActionTemplate(true, attacker, muzzleIndex, TAG_PNAM, TAG_PVEL, -1, -1, thread, targetMode, false);
            addFireProjectileAction(script, thread, out, notification, name);
            addPlaybackAction(script, thread, new WaitForBoltActionTemplate(defender, attacker, false));
            FireProjectileActionTemplate *const back = new FireProjectileActionTemplate(true, defender, 4, TAG_PNAM, TAG_PVEL, attacker, -1, thread, 0, targetMode == 4);
            addFireProjectileAction(script, thread, back, notification, name);
        }
        else
        {
            addFireProjectileAction(script, thread,
                                    new FireProjectileActionTemplate(true, attacker, muzzleIndex, TAG_PNAM, TAG_PVEL, -1, -1, thread, targetMode, false),
                                    notification, name);
        }
    }

    // an attack without a fire message (melee): the defender plays its hit / miss reaction
    void addDefenderReaction(const FireSetupActionTemplate &t, PlaybackScript &script)
    {
        const int thread = script.addThread();
        const int defender = t.getDefenderActorIndex();
        const int damage = getIntOrZero(script, TAG_DAMG);
        addPlaybackAction(script, thread, new PlaySkeletalAnimationActionTemplate(defender, damage > 0 ? TAG_DHAC : TAG_DMAC, true, TAG_DEPS));
    }
}

void CombatFireHooks::setAllowShootingDeadTarget(bool allow) { s_allowShootingDeadTarget = allow; }
bool CombatFireHooks::getAllowShootingDeadTarget() { return s_allowShootingDeadTarget; }
Tag  CombatFireHooks::tagWeapon() { return TAG_AWPN; }
Tag  CombatFireHooks::tagProjectileTrail() { return TAG_PTRL; }

const char *CombatFireHooks::getMuzzleHardpointName(int muzzleIndex)
{
    return muzzleIndex >= 0 && muzzleIndex < cs_muzzleHardpointCount ? cs_muzzleHardpointNames[muzzleIndex] : nullptr;
}

// the target of the shot.  Target mode 0: the script's target actor (the emitter's first defender for "use emitter target"); modes 1 .. 4: the animation target
// of the emitter's creature controller
Object *CombatFireHooks::getTargetObject(const FireProjectileActionTemplate &t, PlaybackScript &script)
{
    const int mode = t.getTargetMode();
    if (mode != FireProjectileActionTemplate::TM_normal)
    {
        if (mode < 1 || mode > 4)
            return nullptr;
        Object *const emitter = getEmitterObject(t, script);
        if (!emitter)
            return nullptr;
        CreatureController *const controller = dynamic_cast<CreatureController *>(emitter->getController());
        if (!controller)
            return nullptr;
        Object *target = nullptr;
        bool flag = false;
        controller->getAnimationLookAtTarget(target, flag);
        return target;
    }
    if (!t.getUseEmitterTargetAsTargetActor())
        return script.getActor(t.getTargetActorIndex());
    CreatureObject *const emitterCreature = dynamic_cast<CreatureObject *>(getEmitterObject(t, script));
    if (!emitterCreature)
        return script.getActor(t.getTargetActorIndex());
    const std::vector<NetworkId> &defenders = emitterCreature->getDefenders();
    if (!defenders.empty())
        return CachedNetworkId(defenders.front()).getObject();
    return script.getActor(t.getTargetActorIndex());
}

bool CombatFireHooks::getProjectileStartPosition(const FireProjectileActionTemplate &t, PlaybackScript &script, const CellProperty *&startCell, Vector &startPosition_w)
{
    Object *const emitter = getEmitterObject(t, script);
    if (!emitter)
        return false;
    startCell = emitter->getParentCell();
    const char *const hardpointName = getMuzzleHardpointName(t.getMuzzleIndex());
    if (!hardpointName)
        return false;
    return getHardpointPosition(*emitter, CrcLowerString(hardpointName), startPosition_w);
}

bool CombatFireHooks::fireProjectileUpdate(const FireProjectileActionTemplate &t, PlaybackScript &script, float deltaTime)
{
    if (!s_allowShootingDeadTarget)
    {
        // a dead or incapacitated creature is not shot at
        if (Object *const target = getTargetObject(t, script))
            if (ClientObject *const clientObject = target->asClientObject())
                if (CreatureObject *const creature = clientObject->asCreatureObject())
                {
                    const uint8_t posture = creature->getVisualPosture();
                    if (posture == CreatureObject::P_dead || posture == CreatureObject::P_incapacitated)
                        return false;
                }
    }

    const CellProperty *startCell = nullptr;
    Vector startPosition_w;
    if (!getProjectileStartPosition(t, script, startCell, startPosition_w))
        return false;

    Vector endPosition_w;
    Object *const targetObject = getTargetObject(t, script);
    if (!targetObject || !getEndPosition(*targetObject, startPosition_w, endPosition_w))
        return false;

    // the weapon's projectile: a tracking one when the shot hits, a non tracking one when it misses (target modes decide, mode 2 is a ricochet)
    bool nonTracking = false;
    bool ricochet = false;
    switch (t.getTargetMode())
    {
    case FireProjectileActionTemplate::TM_normal: nonTracking = !t.getHitSuccessful(); break;
    case FireProjectileActionTemplate::TM_animationTargetNoTrack: nonTracking = true; break;
    case FireProjectileActionTemplate::TM_animationTargetTrackRicochet: nonTracking = false; ricochet = true; break;
    case FireProjectileActionTemplate::TM_animationTargetTrackReflect:
    case FireProjectileActionTemplate::TM_animationTargetTrackReflectTarget: nonTracking = false; break;
    default: nonTracking = true; break;
    }
    const ClientWeaponObjectTemplate *const weaponTemplate = weaponTemplateOf(getWeaponObject(script));
    if (!weaponTemplate)
        return false;
    Projectile *const projectile = dynamic_cast<Projectile *>(weaponTemplate->createProjectile(nonTracking, ricochet));
    if (!projectile)
        return false;
    projectile->setTarget(getTargetObject(t, script));

    setProjectileTransform(*projectile, startCell, startPosition_w, endPosition_w);
    setProjectileVelocityAndLifetime(t, script, *projectile, startPosition_w, endPosition_w);

    // the projectile trail (a swoosh appearance on an object that follows the projectile)
    int trail = 0;
    script.getIntVariable(TAG_PTRL, trail);
    if (trail != 0)
    {
        Object *const trailObject = new MemoryBlockManagedObject;
        trailObject->addNotification(ClientWorld::getIntangibleNotification());
        RenderWorld::addObjectNotifications(*trailObject);
        trailObject->setParentCell(projectile->getParentCell());                                        // vtable +0x34
        trailObject->setTransform_o2p(projectile->getTransform_o2p());                                  // 12 dwords copied, vtable +0x58
        const SwooshAppearanceTemplate *const swooshTemplate = static_cast<const SwooshAppearanceTemplate *>(AppearanceTemplateList::fetch(SwooshAppearanceTemplate::getDefaultTemplate()));
        trailObject->setAppearance(new SwooshAppearance(swooshTemplate, projectile));
        trailObject->addToWorld();                                                                      // vtable +8
    }

    if (t.getWatcherActionIndex() >= 0)
        if (WatcherAction *const watcher = dynamic_cast<WatcherAction *>(script.getAction(t.getWatcherActionThread(), t.getWatcherActionIndex())))
            watcher->setWatcherObject(projectile);

    World::queueObject(projectile);
    createFireClientEvent(t, script);

    // the time since the animation message went off is flown right away
    if (deltaTime > 0.0f)
    {
        if (projectile->alter(deltaTime) == AlterResult::cms_kill)
            projectile->kill();
    }
    return false;
}

void CombatFireHooks::calculateDamagePerFire(int targetMode, int damage, std::vector<int> &damagePerFire)
{
    if (damagePerFire.empty())
        return;                                                                                         // "calculateDamagePerFire() called with an empty vector" (WarningStrictFatal)
    if (damage > 0)
    {
        if (targetMode == 0)
            damagePerFire[static_cast<size_t>(Random::random() % static_cast<int>(damagePerFire.size()))] = damage;
        else if (targetMode == 1)
            damagePerFire[damagePerFire.size() - 1] = damage;
    }
}

void CombatFireHooks::parseFireMessages(const std::vector<std::string> &messageNames, int &shotCount, std::vector<int> &muzzleIndices, bool &hasUnderscore)
{
    int highest = 0;
    for (size_t i = 0; i < messageNames.size(); ++i)
    {
        const char *const name = messageNames[i].c_str();
        if (!(std::strlen(name) > 3) || std::strncmp("fire", name, 4) != 0)
            continue;
        const char *const rest = name + 4;
        const char *const underscore = std::strrchr(rest, '_');
        std::string shotText;
        if (!underscore)
        {
            hasUnderscore = false;
            shotText = rest;
        }
        else
        {
            hasUnderscore = true;
            shotText.assign(rest, static_cast<size_t>(underscore - rest));
        }
        const int shot = std::atoi(shotText.c_str());
        if (shot > highest)
            highest = shot;
        const int muzzle = (underscore ? std::atoi(underscore + 1) : 1) - 1;
        if (shot < 1)
            continue;
        if (static_cast<int>(muzzleIndices.size()) < shot)
            muzzleIndices.resize(static_cast<size_t>(shot), 0);
        muzzleIndices[static_cast<size_t>(shot) - 1] = muzzle;
    }
    shotCount = highest;
}

bool CombatFireHooks::fireSetupUpdate(const FireSetupActionTemplate &t, PlaybackScript &script, float)
{
    std::vector<int> muzzleIndices(8, 0);
    int shotCount = 0;
    bool hasUnderscore = false;
    CallbackAnimationNotification *notification = nullptr;

    // the fire messages of the attacker's attack animation
    bool gotMessages = false;
    if (!script.isActorActive(t.getAttackerActorIndex()))
        shotCount = 0;
    else if (PlaySkeletalAnimationAction *const animationAction = dynamic_cast<PlaySkeletalAnimationAction *>(script.getAction(t.getAnimationThreadIndex(), t.getAnimationActionIndex())))
    {
        notification = animationAction->fetchNotification();
        if (notification && notification->getChannelCount() >= 1)
        {
            if (SkeletalAnimation *const animation = notification->fetchAnimation(0))
            {
                SkeletalAnimation *leaf = animation;
                while (SkeletalAnimation *const next = leaf->resolveSkeletalAnimation())                 // vtable +0x3c
                    leaf = next;
                std::vector<std::string> names;
                const int messageCount = leaf->getMessageCount();                                        // vtable +0x30
                for (int i = 0; i < messageCount; ++i)
                    names.push_back(leaf->getMessageName(i).getString());                                // vtable +0x34
                parseFireMessages(names, shotCount, muzzleIndices, hasUnderscore);
                animation->release();
                gotMessages = true;
            }
        }
    }

    if (!gotMessages)
    {
        if (notification)
            notification->release();
        script.abortPlayback();                                                                          // byte +0x64
        return false;
    }
    if (!notification)
    {
        script.abortPlayback();
        return false;
    }

    if (shotCount == 0)
    {
        addDefenderReaction(t, script);
        notification->release();
        return false;
    }

    int defenderDefense = 0;
    if (script.getIntVariable(TAG_DDFS, defenderDefense) && (defenderDefense == 7 || defenderDefense == 8 || defenderDefense == 9))
        shotCount = 1;                                                                                   // reflected / redirected defenses fire a single shot

    const int damage = getIntOrZero(script, TAG_DAMG);
    std::vector<int> damagePerFire(static_cast<size_t>(shotCount), 0);
    calculateDamagePerFire(t.getTargetMode(), damage, damagePerFire);

    for (int shot = 0; shot < shotCount; ++shot)
    {
        const int muzzleIndex = muzzleIndices[static_cast<size_t>(shot)];
        if (damagePerFire[static_cast<size_t>(shot)] < 1)
        {
            // the defender dodges visibly only when the whole attack was a miss: no damage at all, the first shot, and not the ricochet target mode
            const bool defenderDodges = !(t.getTargetMode() == 2 || damage > 0 || shot != 0);
            addMissShot(t, script, hasUnderscore, shot + 1, muzzleIndex, defenderDodges, notification);
        }
        else
            addHitShot(t, script, hasUnderscore, shot + 1, muzzleIndex, notification);
    }
    notification->release();
    return false;
}

// a copy of the weapon (the script's weapon object, else the template named by the fallback variable) attached to the actor's hand hardpoint
bool CombatFireHooks::cloneWeaponUpdate(const CloneWeaponActionTemplate &t, PlaybackScript &script, float)
{
    const ObjectTemplate *objectTemplate = nullptr;
    if (Object *const weapon = script.getObjectVariable(TAG_AWPN))
    {
        objectTemplate = weapon->getObjectTemplate();
        if (objectTemplate)
            objectTemplate->addReference();                                                             // vtable +4
    }
    else
    {
        std::string templateName;
        if (!script.getStringVariable(t.getFallbackObjectTemplateNameVariable(), templateName) || !AppearanceTemplateList::fileExists(templateName.c_str()))
            return false;
        objectTemplate = ObjectTemplateList::fetch(templateName);
    }
    if (!objectTemplate)
        return false;

    Object *const clone = objectTemplate->createObject();                                                // vtable +0x18
    objectTemplate->releaseReference();                                                                  // vtable +8
    if (!clone)
        return false;

    if (ClientObject *const clientObject = clone->asClientObject())
        clientObject->endBaselines();                                                                    // vtable +0x7c
    RenderWorld::addObjectNotifications(*clone);

    Object *const actor = script.getActor(t.getActorIndex());
    SkeletalAppearance2 *const skeletal = actor ? dynamic_cast<SkeletalAppearance2 *>(actor->getAppearance()) : nullptr;
    if (skeletal)
    {
        std::string hardpointName;
        if (script.getStringVariable(t.getHardpointNameVariable(), hardpointName))
            skeletal->attach(clone, CrcLowerString(hardpointName.c_str()));
    }
    return false;
}
