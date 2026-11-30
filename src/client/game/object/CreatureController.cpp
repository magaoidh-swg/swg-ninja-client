// CreatureController.cpp -- see CreatureController.h.  The animation part of
// the controller (animation state paths, look-at / aim, root motion, turn state) is in CreatureAnimation.cpp.
#include "Fatal.h"
#include "CreatureController.h"

#include "AlterResult.h"
#include "AnimationStatePath.h"
#include "ClientGameAppearanceEvents.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CollisionProperty.h"
#include "Crc.h"
#include "CreatureBuildingExternals.h"
#include "CreatureObject.h"
#include "LookAtTransformModifier.h"
#include "GameObjectTypes.h"
#include "CreatureControllerMath.h"
#include "MessageQueueDataCreature.h"
#include "ObjectExternals.h"
#include "Quaternion.h"
#include "SharedCreatureObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "TransformAnimationResolver.h"

#include <cmath>
#include <cstdlib>

namespace
{
    using ObjectExternals::unimplemented;
    CreatureBuildingExternals::Hooks &creatureBuildingHooks() { return CreatureBuildingExternals::hooks(); }
    ClientObjectExternals::Hooks &clientObjectHooks() { return ClientObjectExternals::hooks(); }

    // x87 with the 53 bit precision control: double arithmetic, floats are stored with a rounding
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // the command crcs computed by the static initialisers (Crc::normalizeAndCalculate of the command names)
    uint32_t s_commandStand = 0;                 // "stand"
    uint32_t s_commandSit = 0;                   // "sit"
    uint32_t s_commandKneel = 0;                 // "kneel"
    uint32_t s_commandProne = 0;                 // "prone"
    uint32_t s_commandSetMood = 0;               // "setMoodInternal"
    uint32_t s_commandAttitudeEvasive = 0;       // "combatAttitudeEvasive"
    uint32_t s_commandAttitudeNeutral = 0;       // "combatAttitudeNeutral"
    uint32_t s_commandAttitudeAggressive = 0;    // "combatAttitudeAggressive"
    bool s_installed = false;

    void enqueueRequest(uint32_t commandCrc, const std::string &text)
    {
        // ClientCommandQueue::enqueueCommand(crc, invalid target, params)
        Unicode::String params(text.begin(), text.end());
        clientObjectHooks().enqueueCommand(commandCrc, NetworkId(), params);
    }
}

void CreatureController::install()
{
    s_commandStand = Crc::normalizeAndCalculate("stand");
    s_commandSit = Crc::normalizeAndCalculate("sit");
    s_commandKneel = Crc::normalizeAndCalculate("kneel");
    s_commandProne = Crc::normalizeAndCalculate("prone");
    s_commandSetMood = Crc::normalizeAndCalculate("setMoodInternal");
    s_commandAttitudeEvasive = Crc::normalizeAndCalculate("combatAttitudeEvasive");
    s_commandAttitudeNeutral = Crc::normalizeAndCalculate("combatAttitudeNeutral");
    s_commandAttitudeAggressive = Crc::normalizeAndCalculate("combatAttitudeAggressive");
    LookAtTransformModifier::setAllowLookAtTargetFunction(&CreatureController::allowLookAtTarget);   // the original sets it in Game::install
    installAnimationNames();   // the rest: the animation state names, the locomotion priority and the two debug flags
    installSkeletalAppearanceHooks();   // the idle actions of the action generators reach the appearance's resolver (CreatureAnimation.cpp)
    if (!ClientGameAppearanceEvents::isInstalled())
        ClientGameAppearanceEvents::install();   // SetupClientGame installs it right before the object classes in the original; idempotent
    s_installed = true;
}

void CreatureController::remove() { s_installed = false; }

CreatureController::CreatureController(Object *newOwner)
    : ClientController(newOwner),
      m_animationValid(false),
      m_firstAlterDone(false),
      m_currentStatePath(new AnimationStatePath),    // two 0xc byte AnimationStatePath objects
      m_previousStatePath(new AnimationStatePath),
      m_hasExtraAnimationToken(false),
      m_extraAnimationToken(),
      m_lookAtOverrideWatcher(0),
      m_targetFlag(false),
      m_postureRequested(false),
      m_hasTurnTarget(false),
      m_turnTarget(0.0f, 0.0f, 0.0f),
      m_lastYaw(0.0f),
      m_turnDirection(0),
      m_turnTimer(0.0f),
      m_turnLogicDisabled(true),
      m_hasTransitionTarget(false),
      m_transitionWatcher(new Watcher<Object>),      // the 8 byte watcher allocated by the constructor
      m_transitionState(-1),
      m_flag54(false),
      m_groundFlag(false),
      m_previousAimFlag(false)
{
}

// the watchers and the two state paths are released
CreatureController::~CreatureController()
{
    delete m_transitionWatcher;
    delete m_lookAtOverrideWatcher;   // +0x28 (NULL unless a look-at override was set)
    delete m_currentStatePath;
    delete m_previousStatePath;
}

CreatureObject *CreatureController::getCreatureOwner() const
{
    Object *const owner = const_cast<CreatureController *>(this)->getOwner();
    ClientObject *const clientObject = owner ? owner->asClientObject() : 0;
    return clientObject ? clientObject->asCreatureObject() : 0;
}

float CreatureController::getTransformSendSpeed() const { return 0.0f; }          // fld
void CreatureController::setServerSnapDuration(float) {}
bool CreatureController::isMoving() const { return false; }
void CreatureController::slot15(float) {}
float CreatureController::getTargetSpeed() const { return 0.0f; }

void CreatureController::setHeldItemState(const AnimationStateNameId *token)
{
    if (token)
    {
        m_hasExtraAnimationToken = true;
        m_extraAnimationToken = *token;
    }
    else
        m_hasExtraAnimationToken = false;
}

void CreatureController::setTurnTarget(const Vector &worldPosition)
{
    m_hasTurnTarget = true;
    m_turnTarget = worldPosition;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// requests of the local player

// stand (0), kneel (1), prone (2), sit (8); other postures send nothing
void CreatureController::requestPosture(uint8_t posture)
{
    uint32_t crc;
    switch (posture)
    {
    case CreatureObject::P_upright: crc = s_commandStand; break;
    case CreatureObject::P_crouched: crc = s_commandKneel; break;
    case CreatureObject::P_prone: crc = s_commandProne; break;
    case CreatureObject::P_sitting: crc = s_commandSit; break;
    default: return;
    }
    enqueueRequest(crc, std::string());
}

void CreatureController::requestAttitude(int8_t attitude)
{
    if (attitude != CreatureObject::S_combatAttitudeEvasive && attitude != CreatureObject::S_combatAttitudeNormal && attitude != CreatureObject::S_combatAttitudeAggressive)
    {
        Warning("setAttitude bad attitude %d", static_cast<int>(attitude));
        return;
    }
    uint32_t crc;
    if (attitude == CreatureObject::S_combatAttitudeEvasive)
        crc = s_commandAttitudeEvasive;
    else if (attitude == CreatureObject::S_combatAttitudeNormal)
        crc = s_commandAttitudeNeutral;
    else
        crc = s_commandAttitudeAggressive;
    enqueueRequest(crc, std::string());
}

// the mood id as the decimal text parameter of "setMoodInternal" (itoa)
void CreatureController::requestMood(unsigned mood)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%u", mood);
    enqueueRequest(s_commandSetMood, buffer);
}

// the pending posture request is dropped when the creature stands; otherwise one stand request is sent per sitting period
void CreatureController::updatePostureRequest()
{
    CreatureObject *const creature = getCreatureOwner();
    if (!creature)
        return;
    if (creature->getVisualPosture() == CreatureObject::P_upright)
    {
        m_postureRequested = false;
        return;
    }
    if (!m_postureRequested)
    {
        creature->setServerPosture(CreatureObject::P_upright);
        m_postureRequested = true;
    }
}

// TargetUpdate (message 0x126, flags 0x83 = send reliable) with the target id
void CreatureController::setLookAtTarget(const NetworkId &target)
{
    MessageQueueDataId *const data = new MessageQueueDataId(target);
    appendMessage(0x126, 0.0f, data, 0x83);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// messages

void CreatureController::handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags)
{
    switch (message)
    {
    case 0x166:   // the music flourish id -> PlayerMusicManager::queueFlourish(owner creature, id) (dynamic_cast of the owner with RTTI)
        if (data)
            if (CreatureObject *const creature = getCreatureOwner())
                if (const MessageQueueDataInt *const flourish = dynamic_cast<const MessageQueueDataInt *>(data))
                    creatureBuildingHooks().queueFlourish(*creature, flourish->getValue());
        return;
    case 0xf2:
        // the animation action request: TransformAnimationResolver::playAction(action name, id, isAdd, no notification) of the owner's skeletal appearance
        if (m_animationValid)
            if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
                if (const MessageQueueDataAnimation *const animation = dynamic_cast<const MessageQueueDataAnimation *>(data))
                {
                    int animationId = 0;
                    bool animationIsAdd = false;
                    appearance->getAnimationResolver().playAction(CrcLowerString(animation->getAction().c_str()), animationId, animationIsAdd, 0);
                }
        return;
    case 0x131:
        if (data)
        {
            if (CreatureObject *const creature = getCreatureOwner())
            {
                // the movement of a sitting / lying creature is cancelled by the client prediction; then the visual posture is set
                const MessageQueueDataPosture *const posture = dynamic_cast<const MessageQueueDataPosture *>(data);
                if (posture)
                    creature->setVisualPosture(posture->getPosture());
            }
        }
        return;
    case 0x13b:   // the server sat the creature on an object: the closest chair around the position; a chair starts the sit playback script
                  // (the chair animation flag +0x8d9 is set first), no chair means the visual posture sitting (8)
        if (data)
            if (CreatureObject *const creature = getCreatureOwner())
                if (const MessageQueueDataSitOnObject *const sit = dynamic_cast<const MessageQueueDataSitOnObject *>(data))
                {
                    if (Object *const chair = creatureBuildingHooks().findClosestChair(sit->getCell(), sit->getPosition()))
                    {
                        creature->setSittingOnChairAnimation(true);
                        creatureBuildingHooks().sitCreatureOnChair(*creature, *chair);
                    }
                    else
                        creature->setVisualPosture(CreatureObject::P_sitting);
                }
        return;
    case 0x229:   // CuiModifierManager::addModifier(id +4, duration +8)
        if (data)
            if (const MessageQueueDataAddBuff *const buff = dynamic_cast<const MessageQueueDataAddBuff *>(data))
                creatureBuildingHooks().addModifier(buff->getModifierId(), buff->getDuration());
        return;
    case 0x22a:   // CuiModifierManager::removeModifier(id +4)
        if (data)
            if (const MessageQueueDataRemoveBuff *const buff = dynamic_cast<const MessageQueueDataRemoveBuff *>(data))
                creatureBuildingHooks().removeModifier(buff->getModifierId());
        return;
    default:
        ClientController::handleMessage(message, value, data, flags);
        return;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// alter

void CreatureController::getFirstDefender(Object *&object, bool &exists) const
{
    CreatureObject *const creature = getCreatureOwner();
    const std::vector<NetworkId> &defenders = creature->getDefenders();
    if (defenders.empty())
    {
        object = 0;
        exists = false;
        return;
    }
    object = CachedNetworkId(defenders.front()).getObject();
    exists = true;
}

// the ground below the owner; a rider uses the ground information of the mount's controller
bool CreatureController::getGroundInfo(bool &onTerrain, float &height, bool &swimming, float &height1, float &height2, Vector &normal) const
{
    (void)height;
    onTerrain = false;
    normal = Vector::unitY;
    swimming = false;
    CreatureObject *creature = getCreatureOwner();
    if (!creature)
        return false;
    if (creature->hasState(CreatureObject::S_ridingMount))
    {
        if (CreatureObject *const mount = creature->getMountedCreature())
            if (mount->getController())
                if (const CreatureController *const mountController = dynamic_cast<const CreatureController *>(mount->getController()))
                    return mountController->getGroundInfo(onTerrain, height, swimming, height1, height2, normal);
    }
    CreatureBuildingExternals::CreatureGroundInfo info;
    info.onTerrain = false;
    info.swimming = false;
    info.normal = Vector::unitY;
    info.height = 0.0f;
    info.waterHeight = 0.0f;
    FastAlters::countWork(FastAlters::WC_groundQueries);   // measurement: a count with SWG_W35_01_COUNTS, nothing else
    // improvement ([ClientImprovements] fastObjectWork): the same query with this controller's record of the chunk's last answer (the same answer, TerrainSeams.cpp)
    if (FastAlters::isObjectWorkOnHere() && creatureBuildingHooks().getCreatureGroundInfoReusing)
    {
        if (!creatureBuildingHooks().getCreatureGroundInfoReusing(*creature, info, m_groundReuse))
            return false;
    }
    else if (!creatureBuildingHooks().getCreatureGroundInfo(*creature, info))
        return false;
    onTerrain = info.onTerrain;
    swimming = info.swimming;
    normal = info.normal;
    height1 = info.height;
    height2 = info.waterHeight;
    return true;
}

float CreatureController::realAlter(float time)
{
    if (m_hasTransitionTarget)
        checkTransitionTarget();

    Object *const owner = getOwner();
    CreatureObject *const creature = getCreatureOwner();
    bool hasMount = false;
    Object *mover = owner;
    if (owner && creature)
    {
        hasMount = creature->getHasMount();
        if (hasMount)
            mover = creature->getMountedCreature();
    }
    if (!mover || !owner || !creature)
        return ClientController::realAlter(time);
    CreatureObject *const moverCreature = mover->asClientObject() ? mover->asClientObject()->asCreatureObject() : 0;

    // turn the mover towards the turn target (a world position)
    if (m_hasTurnTarget)
    {
        const Vector local = mover->getTransform_o2w().rotateTranslate_p2l(m_turnTarget);
        const double angle = std::atan2(d(local.x), d(local.z));
        const double limit = d(3.1415927f) * d(0.011111111f);
        if (getTransformSendSpeed() != 0.0f || std::fabs(angle) <= limit)
            m_hasTurnTarget = false;
        else
        {
            // the extended precision result of getTurnRateExact goes straight into the product (no store before the fmul chain)
            const double turnRate = moverCreature ? moverCreature->getTurnRateExact(0.0f, false) : 0.0;
            const float maxTurn = f(d(3.1415927f) * turnRate * d(time) * d(0.0055555557f));
            const float yaw = f(angle);
            // yaw < -max -> -max; otherwise max when yaw > max, else yaw (an unordered yaw stays as it is)
            float turn = -maxTurn;
            if (!(yaw < -maxTurn))
                turn = yaw > maxTurn ? maxTurn : yaw;
            if (turn != 0.0f)
                mover->yaw_o(turn);   // rotation counter + reorthonormalize every 255
        }
    }

    ClientController::realAlter(time);   // the messages of this frame

    if (!m_firstAlterDone)
    {
        initializeAnimationValidity();   // the owner's appearance is a skeletal appearance
        m_firstAlterDone = true;
    }

    // the look-at target and the aimed flag drive the animation state path and the skeletal appearance's target
    Object *lookAtTarget = 0;
    bool aimed = false;
    getLookAtTarget(lookAtTarget, aimed);
    updateAnimationState(aimed);
    updateAnimationTarget(lookAtTarget);
    if (aimed != m_previousAimFlag)
    {
        updateCombatVisuals(aimed);   // OnEquippedEnteredCombat / OnEquippedExitedCombat to the attachments and wearables
        m_previousAimFlag = aimed;
    }
    if (isMoving())
        applyAnimationLocomotion(time);   // the root motion of the animation moves / turns the owner
    releaseLookAtOverride();          // the one-frame override of the player controller is consumed

    // the ground below the creature
    bool onTerrain = false;
    Vector normal(0.0f, 0.0f, 0.0f);
    float height1 = 0.0f;
    float height2 = 0.0f;
    float heightUnused = 0.0f;
    bool swimming = false;
    const bool haveGround = getGroundInfo(onTerrain, heightUnused, swimming, height1, height2, normal);
    m_groundFlag = swimming;
    const bool isCreatureType = GameObjectTypes::isTypeOf(owner->asClientObject()->getGameObjectType(), GameObjectTypes::GOT_vehicle);

    if (isCreatureType && haveGround)
    {
        // follow the ground: move the mover so that its y equals the terrain (or water) height
        const float groundHeight = m_groundFlag ? height2 : height1;
        const float dy = f(d(groundHeight) - d(mover->getTransform_o2w().matrix[1][3]));
        mover->move_p(Vector(f(d(dy) * d(Vector::unitY.x)), f(d(dy) * d(Vector::unitY.y)), f(d(dy) * d(Vector::unitY.z))));
    }

    if (!hasMount)
    {
        // align the creature with the up vector (or with the terrain normal for postures that follow the terrain)
        const SharedCreatureObjectTemplate *const creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(owner->getObjectTemplate());
        if (creatureTemplate)
        {
            Transform current = owner->getTransform_o2p();
            Vector up = Vector::unitY;
            if (!m_groundFlag && ((!isCreatureType && creature->hasState(CreatureObject::S_mountedCreature)) ||
                                  (onTerrain && creatureTemplate->getPostureAlignToTerrain(creature->getVisualPosture()))))
                up = normal;

            // the frame construction of the original: i = j x k, k = i x j
            Transform target = current;
            CreatureControllerMath::rebuildFrameGround(target, up);

            if (!current.approximates(target, 0.0005f, 0.001f))
            {
                const Vector oldPosition(current.matrix[0][3], current.matrix[1][3], current.matrix[2][3]);
                if (current.approximates(target, 0.005f, 0.001f))
                {
                    owner->setTransform_o2p(target);   // the target differs from the current transform by less than 0.005: use it as it is
                    updateTurnState(time);
                    m_turnLogicDisabled = false;
                    return 0.0f;
                }
                // otherwise a quarter of the way: slerp(current, target, 0.25).  The slerp builds a rotation without translation; the original then
                // copies the owner's current translation (+0x5c / +0x6c / +0x7c) into m03 / m13 / m23 of the blended transform
                // before the 12 floats are copied into +0x50, so the creature keeps its position.
                const Quaternion from(current);
                const Quaternion to(target);
                const Quaternion step = from.slerp(to, 0.25f);
                Transform blended;
                step.getTransform(&blended);
                blended.reorthonormalize();
                blended.matrix[0][3] = oldPosition.x;
                blended.matrix[1][3] = oldPosition.y;
                blended.matrix[2][3] = oldPosition.z;
                owner->setTransform_o2p(blended);
            }
        }
        updateTurnState(time);
        m_turnLogicDisabled = false;
        return 0.0f;
    }

    // riding: a rider without an own rotation sits at the identity of the seat
    if (CollisionProperty *const collision = owner->getCollisionProperty())   // [owner + 0x8c]
        collision->updateExtents();
    if (owner->getTransform_o2p() != Transform::identity && creature->getMountedCreature())
        owner->setTransform_o2p(Transform::identity);    // copied as a whole (the translation too)
    m_turnLogicDisabled = false;
    return 0.0f;
}
