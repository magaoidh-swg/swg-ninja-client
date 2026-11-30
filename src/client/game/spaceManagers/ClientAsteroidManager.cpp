// ClientAsteroidManager.cpp -- see ClientAsteroidManager.h.
#include "ClientAsteroidManager.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "AsteroidDynamics.h"
#include "Audio.h"
#include "BoxExtent.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Extent.h"
#include "Game.h"
#include "MathCommon.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "Random.h"
#include "RotationDynamics.h"
#include "ShipObject.h"
#include "SharedObjectTemplate.h"
#include "SpaceManagersExternals.h"
#include "Watcher.h"
#include "X87Precision.h"

#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
    // pi is SharedMath::PI (the client reads its own copy of the float)
    const float cs_randomScale = 4.656612873077393e-10f;
    const float cs_randomScale2 = 1.862645149230957e-09f;
    const float cs_enterFieldRange = 100.0f;                  // 0x58df.. compare constant
    const size_t cs_maxRadialCreatesPerFrame = 20;
    const float cs_minRadialFlyawaySpeed = 10.0f;
    const float cs_flyawayFactor = 1.2f;
    const float cs_instantiateTimerInterval = 2.0f;

    // the x87 precision control of the process at the time of the call (24 bit in the retail client) decides how the register values are rounded
    inline double rd(double v) { const X87::Rounder rr; return rr(v); }
    inline float fl(double v) { return static_cast<float>(rd(v)); }

    // Vector::distanceToLineSegment with its callee findClosestPointOnLineSegment: the shared Vector class evaluates these at double
    // precision, the retail client runs the x87 at 24 bits, so every register operation of the two functions is rounded here by the Rounder.  In the original
    // dx and dz stay in registers, dy is stored to a float, the parameter t stays in a register and is clamped to [0, 1].
    float distanceToLineSegmentX87(const Vector &p, const Vector &a, const Vector &b)
    {
        const double dx = rd(static_cast<double>(b.x) - a.x);
        const float dy = static_cast<float>(rd(static_cast<double>(b.y) - a.y));   // stored as a float
        const double dz = rd(static_cast<double>(b.z) - a.z);
        const double denominator = rd(rd(rd(dz * dz) + rd(static_cast<double>(dy) * dy)) + rd(dx * dx));
        Vector closest = a;
        if (!(denominator < static_cast<double>(1.0e-5f)))                    // the float constant; not below (or unordered) goes on
        {
            const double px = rd(static_cast<double>(p.x) - a.x);
            const double py = rd(static_cast<double>(p.y) - a.y);
            const double pz = rd(static_cast<double>(p.z) - a.z);
            double t = rd(rd(rd(rd(pz * dz) + rd(py * dy)) + rd(px * dx)) / denominator);
            if (t < 0.0)
                t = 0.0;
            else if (t > 1.0)
                t = 1.0;                                                     // a NaN passes through unchanged
            const float sx = static_cast<float>(rd(dx * t));                  // stored as a float
            const float sy = static_cast<float>(rd(static_cast<double>(dy) * t));   // stored as a float
            const double sz = rd(dz * t);
            closest = Vector(static_cast<float>(rd(static_cast<double>(sx) + a.x)), static_cast<float>(rd(static_cast<double>(sy) + a.y)),
                             static_cast<float>(rd(sz + a.z)));
        }
        const double ex = rd(static_cast<double>(p.x) - closest.x);
        const double ey = rd(static_cast<double>(p.y) - closest.y);
        const double ez = rd(static_cast<double>(p.z) - closest.z);
        return static_cast<float>(rd(std::sqrt(rd(rd(rd(ez * ez) + rd(ey * ey)) + rd(ex * ex)))));
    }

    // (hi - lo) * rand * 2^-31 + lo in x87 registers, stored as a float
    float randomRealBetween(float lo, float hi)
    {
        const double rawRandom = static_cast<double>(Random::random());
        return fl(rd(rd(rawRandom * rd(static_cast<double>(hi) - static_cast<double>(lo))) * static_cast<double>(cs_randomScale)) + static_cast<double>(lo));
    }

    struct RadialAsteroidTracker   // 0x24 bytes
    {
        Watcher<Object> m_rock;                          // +4
        float m_spawnRange;                              // +8
        float m_deleteRange;                             // +0xc
        Vector m_relativePosition;                       // +0x10 (position in the space of the topmost container of the player)
        bool m_hitLastFrame;                             // +0x1c
        const ClientEffectTemplate *m_hitEffect;         // +0x20

        RadialAsteroidTracker(Object *asteroid, float spawnRange, float deleteRange, const Vector &relativePosition, const ClientEffectTemplate *hitEffect)
        : m_rock(asteroid), m_spawnRange(spawnRange), m_deleteRange(deleteRange), m_relativePosition(relativePosition), m_hitLastFrame(false), m_hitEffect(hitEffect)
        {
        }
    };

    struct ClientAsteroidFieldData : public AsteroidGenerationManager::AsteroidFieldData   // 0xa4 bytes
    {
        std::vector<AsteroidGenerationManager::AsteroidData> m_asteroidData;      // +0x7c
        std::vector<Watcher<ClientObject> > m_asteroidObjects;                      // +0x88
        float m_percentInstantiated;                                                // +0x94
        std::vector<const ClientEffectTemplate *> m_radialHitEffectTemplates;      // +0x98

        ClientAsteroidFieldData(const AsteroidGenerationManager::AsteroidFieldData &sharedData, const std::vector<AsteroidGenerationManager::AsteroidData> &asteroidData)
        : AsteroidGenerationManager::AsteroidFieldData(sharedData), m_asteroidData(asteroidData), m_asteroidObjects(static_cast<size_t>(sharedData.count)),
          m_percentInstantiated(0.0f)
        {
            // preload all the hit effects so that they will not stutter when played
            for (std::vector<AsteroidGenerationManager::RadialAsteroidData>::const_iterator i = radialData.begin(); i != radialData.end(); ++i)
                m_radialHitEffectTemplates.push_back(ClientEffectTemplateList::fetch(CrcLowerString(i->hitEffectName.c_str())));
        }

        ~ClientAsteroidFieldData()   // the asteroid objects stay in the world, only the watchers go away
        {
            for (std::vector<const ClientEffectTemplate *>::const_iterator i = m_radialHitEffectTemplates.begin(); i != m_radialHitEffectTemplates.end(); ++i)
                if (*i)
                    (*i)->release();
        }
    };

    typedef std::map<int, ClientAsteroidFieldData *> FieldMap;
    FieldMap s_fieldData;
    const ClientAsteroidFieldData *s_currentAsteroidFieldData = 0;
    int s_fieldsEnd = 0;
    bool s_inAsteroidField = false;
    size_t s_targetNumRadialAsteroids = 0;
    std::vector<RadialAsteroidTracker *> s_radialAsteroids;
    float s_instantiateTimerTime = 0.0f;
    bool s_installed = false;
    bool s_listenForServerAsteroidData = false;
    bool s_currentListenForServerAsteroidData = false;
    SoundId s_currentSoundId;
    bool s_playingSound = false;

    ClientAsteroidFieldData *fieldAt(int fieldId)
    {
        ClientAsteroidFieldData *&slot = s_fieldData[fieldId];   // std::map::operator[] like the original
        return slot;
    }

    // distance from the player to the edge of a field, -1 without a player
    float getDistanceToFieldOfPlayer(int fieldId)
    {
        Object *const player = SpaceManagersExternals::hooks().getPlayer();
        if (!player)
            return -1.0f;
        const Vector loc = player->getTransform_o2w().getPosition_p();
        return ClientAsteroidManager::getDistanceToField(loc, *fieldAt(fieldId));
    }

    void generateField(int handle, const AsteroidGenerationManager::AsteroidFieldData &fieldData)
    {
        if (!s_installed)
            return;
        std::vector<AsteroidGenerationManager::AsteroidData> asteroidData;
        if (!AsteroidGenerationManager::generateField(fieldData, asteroidData))
            return;
        if (asteroidData.size() != static_cast<size_t>(fieldData.count))
            return;
        s_fieldData[handle] = new ClientAsteroidFieldData(fieldData, asteroidData);
    }

    // instantiate the given fraction of the asteroids of a field; asteroids above it are killed
    void instantiateField(int handle, float percentToCreate)
    {
        ClientAsteroidFieldData *const field = fieldAt(handle);
        const std::vector<AsteroidGenerationManager::AsteroidData> &asteroidData = field->m_asteroidData;
        std::vector<Watcher<ClientObject> > &asteroidList = field->m_asteroidObjects;

        // percent * count truncated to an integer: the product is an x87 register value
        const size_t numToCreate = static_cast<size_t>(static_cast<long long>(rd(static_cast<double>(percentToCreate) * static_cast<double>(asteroidData.size()))));

        for (size_t i = 0; i != asteroidData.size(); ++i)
        {
            if (i < numToCreate)
            {
                if (asteroidList[i].getPointer())
                    continue;

                const auto crcString = ObjectTemplateList::lookUp(asteroidData[i].templateCrc);
                Object *const createdObject = ObjectTemplateList::createObject(crcString.text);
                ClientObject *const newAsteroid = createdObject ? createdObject->asClientObject() : 0;
                if (!newAsteroid)
                    continue;

                newAsteroid->endBaselines();
                ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*newAsteroid);   // RenderWorld::addObjectNotifications
                newAsteroid->addToWorld();
                newAsteroid->setPosition_p(asteroidData[i].position);
                const float scale = asteroidData[i].scale;
                newAsteroid->setScale(Vector(scale, scale, scale));
                newAsteroid->yaw_o(asteroidData[i].orientation.x);
                newAsteroid->pitch_o(asteroidData[i].orientation.y);
                newAsteroid->roll_o(asteroidData[i].orientation.z);

                RotationDynamics *const rotationDynamics = new RotationDynamics(newAsteroid, asteroidData[i].rotationVector);
                rotationDynamics->setState(true);
                newAsteroid->setDynamics(rotationDynamics);

                asteroidList[i] = newAsteroid;
            }
            else if (asteroidList[i].getPointer())
            {
                // client moved away from the field, so the percentage decreased
                asteroidList[i]->kill();
                asteroidList[i] = static_cast<ClientObject *>(0);
            }
        }
    }

    void enterAsteroidField(int fieldId)
    {
        s_inAsteroidField = true;
        s_currentAsteroidFieldData = fieldAt(fieldId);
        s_targetNumRadialAsteroids = static_cast<size_t>(s_currentAsteroidFieldData->radialCount);
        if (!s_currentAsteroidFieldData->soundEffect.empty())
        {
            if (s_playingSound)
                Audio::stopSound(s_currentSoundId, 5.0f);
            s_currentSoundId = Audio::playSound(s_currentAsteroidFieldData->soundEffect.c_str(), static_cast<const AudioCell *>(0));
            s_playingSound = true;
        }
    }

    void leaveAsteroidField()
    {
        s_inAsteroidField = false;
        s_targetNumRadialAsteroids = 0;
        s_currentAsteroidFieldData = 0;
        if (s_playingSound)
        {
            Audio::stopSound(s_currentSoundId, 5.0f);
            s_currentSoundId = SoundId();
            s_playingSound = false;
        }
    }

    void rollAndPitchRandomly(Object &asteroid)
    {
        // roll_o((PI - -PI) * rand * 2^-31 + -PI): the second draw of the pair is pitch_o(rand * PI * 2^-31)
        const double rawRoll = static_cast<double>(Random::random());
        const float roll = fl(rd(rd(rawRoll * rd(static_cast<double>(SharedMath::PI) - static_cast<double>(-SharedMath::PI))) * static_cast<double>(cs_randomScale)) + static_cast<double>(-SharedMath::PI));
        if (roll != 0.0f)
            asteroid.roll_o(roll);
        const double rawPitch = static_cast<double>(Random::random());
        const float pitch = fl(rd(rd(rawPitch * static_cast<double>(SharedMath::PI)) * static_cast<double>(cs_randomScale)));
        if (pitch != 0.0f)
            asteroid.pitch_o(pitch);
    }

    // spawn radial rocks around the player
    void makeNewRadialAsteroids(size_t howMany)
    {
        Object *const player = SpaceManagersExternals::hooks().getPlayer();
        if (!player)
            return;   // wait until there is a player
        Object *const topmost = SpaceManagersExternals::hooks().getTopmostContainer(*player);
        if (!topmost || howMany == 0)
            return;

        for (; howMany != 0; --howMany)
        {
            // the choice: rand * likelihoodSum * 2^-31, then the likelihoods are subtracted until it is <= 0 (all in x87 registers)
            const double rawChoice = static_cast<double>(Random::random());
            double choice = rd(rd(rawChoice * static_cast<double>(s_currentAsteroidFieldData->radialLikelihoodSum)) * static_cast<double>(cs_randomScale));
            size_t choiceIndex = 0;
            for (std::vector<AsteroidGenerationManager::RadialAsteroidData>::const_iterator j = s_currentAsteroidFieldData->radialData.begin();
                 j != s_currentAsteroidFieldData->radialData.end(); ++j)
            {
                choice = rd(choice - static_cast<double>(j->likelihood));
                if (choice <= 0.0)
                {
                    Object *const asteroid = new Object();

                    const float scale = randomRealBetween(j->scaleMin, j->scaleMax);
                    asteroid->setScale(Vector(scale, scale, scale));

                    const AppearanceTemplate *const appearanceTemplate = AppearanceTemplateList::fetch(j->appearance.c_str());
                    asteroid->setAppearance(appearanceTemplate->createAppearance());   // the template reference is not released

                    // a random location around the player: the draws are y, x, z
                    const Vector playerLocation_w = player->getTransform_o2w().getPosition_p();
                    const float zHi = fl(static_cast<double>(playerLocation_w.z) + j->spawnRange);
                    const float zLo = fl(static_cast<double>(playerLocation_w.z) - j->spawnRange);
                    const float yLo = fl(static_cast<double>(playerLocation_w.y) - j->spawnRange);
                    const float yHi = fl(static_cast<double>(playerLocation_w.y) + j->spawnRange);
                    const float y = randomRealBetween(yLo, yHi);
                    const float xLo = fl(static_cast<double>(playerLocation_w.x) - j->spawnRange);
                    const float xHi = fl(static_cast<double>(playerLocation_w.x) + j->spawnRange);
                    const float x = randomRealBetween(xLo, xHi);
                    const float z = randomRealBetween(zLo, zHi);
                    asteroid->setPosition_p(Vector(x, y, z));

                    // face a random direction
                    rollAndPitchRandomly(*asteroid);

                    ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*asteroid);
                    {
                        const ObjectNotification *const notification = ClientObjectExternals::hooks().getTangibleNotTargetableNotification();
                        if (notification)
                            asteroid->addNotification(*notification);
                    }

                    if (ClientAsteroidManager::isInField(asteroid->getTransform_o2w().getPosition_p(), *s_currentAsteroidFieldData))
                        asteroid->addToWorld();   // only visible inside the field

                    const Vector relativePosition = topmost->rotateTranslate_w2o(asteroid->getTransform_o2w().getPosition_p());
                    const ClientAsteroidFieldData *const field = s_currentAsteroidFieldData;
                    const ClientEffectTemplate *const effect = choiceIndex < field->m_radialHitEffectTemplates.size() ? field->m_radialHitEffectTemplates[choiceIndex] : 0;
                    s_radialAsteroids.push_back(new RadialAsteroidTracker(asteroid, j->spawnRange, j->deleteRange, relativePosition, effect));
                    break;
                }
                ++choiceIndex;
            }
        }
    }

    // move / bounce / recycle the radial rocks
    void moveRocks()
    {
        Object *const player = SpaceManagersExternals::hooks().getPlayer();
        if (!player)
            return;
        Object *const topmost = SpaceManagersExternals::hooks().getTopmostContainer(*player);
        if (!topmost)
            return;

        float shipSpeed = 0.0f;
        ClientObject *const topmostClient = topmost->asClientObject();
        if (topmostClient && topmostClient->asShipObject())
            shipSpeed = topmostClient->asShipObject()->getCurrentSpeed();
        // flyaway = max(speed * 1.2, 10): the product is stored as a float, then compared with 10.0
        const float scaledSpeed = fl(static_cast<double>(shipSpeed) * static_cast<double>(cs_flyawayFactor));
        const float flyawaySpeed = (cs_minRadialFlyawaySpeed <= scaledSpeed) ? scaledSpeed : cs_minRadialFlyawaySpeed;

        const Vector playerLocation_w = topmost->getTransform_o2w().getPosition_p();
        const AxialBox collisionBox = topmost->getTangibleExtent();
        const BoxExtent extent(collisionBox);

        for (size_t index = 0; index < s_radialAsteroids.size();)
        {
            RadialAsteroidTracker *const tracker = s_radialAsteroids[index];
            Object *const asteroid = tracker->m_rock.getPointer();
            if (!asteroid)
            {
                // the asteroid was deleted by something else: replace the tracker with the last one
                delete tracker;
                s_radialAsteroids[index] = s_radialAsteroids.back();
                s_radialAsteroids.pop_back();
                continue;
            }

            Vector newRelativePosition_o = topmost->rotateTranslate_w2o(asteroid->getTransform_o2w().getPosition_p());
            if (asteroid->isInWorld())
            {
                float time = 0.0f;
                Vector normal_o(0.0f, 0.0f, 0.0f);
                if (extent.intersect(tracker->m_relativePosition, newRelativePosition_o, &normal_o, &time))
                {
                    if (!tracker->m_hitLastFrame)   // an asteroid that gets inside the ship somehow hits only once
                    {
                        const Vector &rel = tracker->m_relativePosition;
                        // hitPosition_o = rel + (newRel - rel) * time  (z, y, x in x87 registers, stored as floats)
                        const Vector hitPosition_o(fl(rd(rd(static_cast<double>(newRelativePosition_o.x) - rel.x) * time) + rel.x),
                                                   fl(rd(rd(static_cast<double>(newRelativePosition_o.y) - rel.y) * time) + rel.y),
                                                   fl(rd(rd(static_cast<double>(newRelativePosition_o.z) - rel.z) * time) + rel.z));
                        const Vector hitPosition_w = topmost->rotateTranslate_o2w(hitPosition_o);

                        if (tracker->m_hitEffect)
                        {
                            ClientEffect *const clientEffect = tracker->m_hitEffect->createClientEffect(asteroid->getParentCell(), hitPosition_w, Vector::unitY);
                            if (clientEffect)
                            {
                                clientEffect->execute();
                                delete clientEffect;
                            }
                        }

                        // and send it flying
                        asteroid->setPosition_w(hitPosition_w);
                        const Vector incident(fl(static_cast<double>(rel.x) - hitPosition_o.x), fl(static_cast<double>(rel.y) - hitPosition_o.y), fl(static_cast<double>(rel.z) - hitPosition_o.z));
                        Vector newDirection_o = normal_o.reflectOutgoing(incident);
                        newDirection_o.normalize();

                        // the spin: rand * 2^-29 - 2 for y, x, z (the draws are in that order)
                        const float spinY = fl(rd(rd(static_cast<double>(Random::random()) * static_cast<double>(cs_randomScale2)) - 2.0));
                        const float spinX = fl(rd(rd(static_cast<double>(Random::random()) * static_cast<double>(cs_randomScale2)) - 2.0));
                        const float spinZ = fl(rd(rd(static_cast<double>(Random::random()) * static_cast<double>(cs_randomScale2)) - 2.0));
                        const Vector spin(spinX, spinY, spinZ);

                        const Vector direction_w = topmost->rotate_o2w(newDirection_o);
                        const Vector velocity(fl(static_cast<double>(direction_w.x) * flyawaySpeed), fl(static_cast<double>(direction_w.y) * flyawaySpeed),
                                              fl(static_cast<double>(direction_w.z) * flyawaySpeed));
                        asteroid->setDynamics(new AsteroidDynamics(asteroid, velocity, spin));
                        asteroid->scheduleForAlter();
                        newRelativePosition_o = hitPosition_o;
                    }
                    tracker->m_hitLastFrame = true;
                }
                else
                    tracker->m_hitLastFrame = false;
            }
            tracker->m_relativePosition = newRelativePosition_o;

            // out of range?  |player - asteroid|^2 > deleteRange^2
            const Vector asteroidPosition_w = asteroid->getTransform_o2w().getPosition_p();
            const double ex = rd(static_cast<double>(playerLocation_w.x) - asteroidPosition_w.x);
            const double ey = rd(static_cast<double>(playerLocation_w.y) - asteroidPosition_w.y);
            const double ez = rd(static_cast<double>(playerLocation_w.z) - asteroidPosition_w.z);
            const double distanceSquared = rd(rd(rd(ez * ez) + rd(ey * ey)) + rd(ex * ex));
            const double deleteRangeSquared = rd(static_cast<double>(tracker->m_deleteRange) * tracker->m_deleteRange);
            if (deleteRangeSquared < distanceSquared)
            {
                if (s_radialAsteroids.size() > s_targetNumRadialAsteroids)
                {
                    // too many rocks already: remove this one
                    delete asteroid;
                    delete tracker;
                    s_radialAsteroids[index] = s_radialAsteroids.back();
                    s_radialAsteroids.pop_back();
                    continue;
                }

                // out of range: move back around the player
                if (asteroid->isInWorld())
                    asteroid->removeFromWorld();
                if (asteroid->getDynamics())
                    asteroid->setDynamics(0);   // a rock that was sent flying stops: it is pretended to be a new one

                const Vector awayFromPlayer = asteroid->getTransform_o2w().getPosition_p();
                Vector adjustment_w(fl(static_cast<double>(playerLocation_w.x) - awayFromPlayer.x), fl(static_cast<double>(playerLocation_w.y) - awayFromPlayer.y),
                                    fl(static_cast<double>(playerLocation_w.z) - awayFromPlayer.z));
                adjustment_w.normalize();
                asteroid->setPosition_w(playerLocation_w);
                const float spawnRange = tracker->m_spawnRange;
                asteroid->move_p(Vector(fl(static_cast<double>(adjustment_w.x) * spawnRange), fl(static_cast<double>(adjustment_w.y) * spawnRange),
                                        fl(static_cast<double>(adjustment_w.z) * spawnRange)));

                rollAndPitchRandomly(*asteroid);

                if (ClientAsteroidManager::isInField(asteroid->getTransform_o2w().getPosition_p(), *s_currentAsteroidFieldData))
                    asteroid->addToWorld();

                tracker->m_relativePosition = topmost->rotateTranslate_w2o(asteroid->getTransform_o2w().getPosition_p());
            }
            ++index;
        }
    }
}

void ClientAsteroidManager::install()
{
    s_installed = true;
    s_listenForServerAsteroidData = false;
    s_currentListenForServerAsteroidData = false;

    AsteroidGenerationManager::registerGetExtentRadiusFunction(&ClientAsteroidManager::getExtentRadius);
    DebugFlags::registerFlag(s_listenForServerAsteroidData, "ClientGame/ClientAsteroidManager", "renderServerAsteroidData");
    ExitChain::add(&ClientAsteroidManager::remove, "ClientAsteroidManager::remove");
}

void ClientAsteroidManager::remove()
{
    DebugFlags::unregisterFlag(s_listenForServerAsteroidData);
    doCleanup();
    s_installed = false;
}

void ClientAsteroidManager::doCleanup()
{
    s_currentAsteroidFieldData = 0;
    for (FieldMap::iterator i = s_fieldData.begin(); i != s_fieldData.end(); ++i)
        delete i->second;
    s_fieldData.clear();
    s_fieldsEnd = 0;
    s_inAsteroidField = false;

    for (size_t i = 0; i < s_radialAsteroids.size(); ++i)
    {
        RadialAsteroidTracker *const tracker = s_radialAsteroids[i];
        if (tracker->m_rock.getPointer())
            delete tracker->m_rock.getPointer();
        delete tracker;
    }
    s_radialAsteroids.clear();
    s_targetNumRadialAsteroids = 0;
}

void ClientAsteroidManager::setupStaticFields(const std::string &sceneName)
{
    doCleanup();

    AsteroidGenerationManager::loadStaticFieldDataForScene(sceneName, false);
    const std::vector<AsteroidGenerationManager::AsteroidFieldData> &data = AsteroidGenerationManager::getDataForScene(sceneName);
    for (std::vector<AsteroidGenerationManager::AsteroidFieldData>::const_iterator i = data.begin(); i != data.end(); ++i)
    {
        generateField(s_fieldsEnd, *i);
        ++s_fieldsEnd;
    }
}

void ClientAsteroidManager::update(float elapsedTime)
{
    if (s_listenForServerAsteroidData != s_currentListenForServerAsteroidData)
    {
        if (s_listenForServerAsteroidData)
            ClientCommandQueue::enqueueCommand(std::string("serverAsteroidDataListen"), NetworkId::cms_invalid, Unicode::String());
        else
            ClientCommandQueue::enqueueCommand(std::string("serverasteroidDatatopListening"), NetworkId::cms_invalid, Unicode::String());
        s_currentListenForServerAsteroidData = s_listenForServerAsteroidData;
    }

    if (s_radialAsteroids.size() < s_targetNumRadialAsteroids)
    {
        // create only a few radial asteroids per frame to limit the stutter on entering a field
        const size_t missing = s_targetNumRadialAsteroids - s_radialAsteroids.size();
        makeNewRadialAsteroids(missing < cs_maxRadialCreatesPerFrame ? missing : cs_maxRadialCreatesPerFrame);
    }

    if (!s_radialAsteroids.empty())
        moveRocks();

    // Timer::updateZero(2 seconds)
    s_instantiateTimerTime = fl(static_cast<double>(s_instantiateTimerTime) + elapsedTime);
    if (cs_instantiateTimerInterval <= s_instantiateTimerTime)
    {
        s_instantiateTimerTime = 0.0f;
        bool nowInAsteroidField = false;

        for (int fieldId = 0; fieldId != s_fieldsEnd; ++fieldId)
        {
            ClientAsteroidFieldData *const fieldData = fieldAt(fieldId);
            const float distance = getDistanceToFieldOfPlayer(fieldId);
            float instantiatePercent = 0.0f;

            if (0.0f <= distance)
            {
                if (distance < cs_enterFieldRange)
                    nowInAsteroidField = true;

                if (fieldData->viewAllDistance <= distance)
                {
                    if (distance <= fieldData->maxViewableDistance)
                        instantiatePercent = fl(1.0 - rd(rd(static_cast<double>(distance) - fieldData->viewAllDistance) /
                                                         rd(static_cast<double>(fieldData->maxViewableDistance) - fieldData->viewAllDistance)));
                    else
                        instantiatePercent = 0.0f;
                }
                else
                    instantiatePercent = 1.0f;
            }

            // always add asteroids as the client gets closer; remove them only when the client got far enough away
            if (fieldData->m_percentInstantiated < instantiatePercent || 0.25f < std::fabs(instantiatePercent - fieldData->m_percentInstantiated) ||
                (instantiatePercent == 0.0f && fieldData->m_percentInstantiated != 0.0f))
            {
                instantiateField(fieldId, instantiatePercent);
                fieldData->m_percentInstantiated = instantiatePercent;
            }

            if (!s_inAsteroidField && nowInAsteroidField)
                enterAsteroidField(fieldId);
        }

        if (s_inAsteroidField && !nowInAsteroidField)
            leaveAsteroidField();
    }
}

float ClientAsteroidManager::getExtentRadius(uint32_t sharedTemplateCrc)
{
    float radius = 0.0f;
    const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(sharedTemplateCrc);
    if (objectTemplate)
    {
        const SharedObjectTemplate *const sharedTemplate = objectTemplate->asSharedObjectTemplate();
        if (sharedTemplate)
        {
            const AppearanceTemplate *const appearanceTemplate = AppearanceTemplateList::fetch(sharedTemplate->getAppearanceFilename().c_str());
            if (appearanceTemplate)
            {
                const Extent *const extent = appearanceTemplate->getCollisionExtent();
                if (extent)
                {
                    radius = extent->getSphere().getRadius();
                    if (radius == 0.0f)
                        radius = 5.0f;
                }
                AppearanceTemplateList::release(appearanceTemplate);
            }
        }
        objectTemplate->releaseReference();
    }
    return radius;
}

float ClientAsteroidManager::getDistanceToField(const Vector &loc, const AsteroidGenerationManager::AsteroidFieldData &fieldData)
{
    double result = 0.0;
    if (fieldData.fieldType == AsteroidGenerationManager::AsteroidFieldData::FT_cube)
    {
        // sqrt((z-cz)^2 + (y-cy)^2 + (x-cx)^2) in x87 registers
        const double dx = rd(static_cast<double>(loc.x) - fieldData.centerPosition.x);
        const double dy = rd(static_cast<double>(loc.y) - fieldData.centerPosition.y);
        const double dz = rd(static_cast<double>(loc.z) - fieldData.centerPosition.z);
        result = rd(std::sqrt(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx))));
    }
    else if (fieldData.fieldType == AsteroidGenerationManager::AsteroidFieldData::FT_spline)
    {
        // the shortest distance to any of the segments
        float shortest = 8000.0f;
        const std::vector<Vector> &points = fieldData.splineControlPoints;
        for (size_t i = 0; i + 1 < points.size(); ++i)
        {
            const float d = distanceToLineSegmentX87(loc, points[i], points[i + 1]);
            shortest = (shortest <= d) ? shortest : d;
        }
        result = shortest;
    }
    else
        return 0.0f;

    // the result is the distance to the edge: the radius is subtracted, negative values are clamped to 0
    result = rd(result - static_cast<double>(fieldData.radius));
    if (result < 0.0)
        result = 0.0;
    return static_cast<float>(result);
}

bool ClientAsteroidManager::isInField(const Vector &position_w, const AsteroidGenerationManager::AsteroidFieldData &fieldData)
{
    if (fieldData.fieldType == AsteroidGenerationManager::AsteroidFieldData::FT_cube)
    {
        const double dx = rd(static_cast<double>(position_w.x) - fieldData.centerPosition.x);
        const double dy = rd(static_cast<double>(position_w.y) - fieldData.centerPosition.y);
        const double dz = rd(static_cast<double>(position_w.z) - fieldData.centerPosition.z);
        const double distanceSquared = rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx));
        return distanceSquared < rd(static_cast<double>(fieldData.radius) * fieldData.radius);
    }
    if (fieldData.fieldType == AsteroidGenerationManager::AsteroidFieldData::FT_spline)
        return getDistanceToField(position_w, fieldData) <= 0.0f;
    return false;
}

int ClientAsteroidManager::getFieldCount() { return static_cast<int>(s_fieldData.size()); }

int ClientAsteroidManager::getInstantiatedAsteroidCount(int fieldId)
{
    FieldMap::const_iterator it = s_fieldData.find(fieldId);
    if (it == s_fieldData.end())
        return 0;
    int count = 0;
    for (size_t i = 0; i < it->second->m_asteroidObjects.size(); ++i)
        if (it->second->m_asteroidObjects[i].getPointer())
            ++count;
    return count;
}

float ClientAsteroidManager::getPercentInstantiated(int fieldId)
{
    FieldMap::const_iterator it = s_fieldData.find(fieldId);
    return it == s_fieldData.end() ? 0.0f : it->second->m_percentInstantiated;
}

int ClientAsteroidManager::getRadialAsteroidCount() { return static_cast<int>(s_radialAsteroids.size()); }
int ClientAsteroidManager::getTargetRadialAsteroidCount() { return static_cast<int>(s_targetNumRadialAsteroids); }
bool ClientAsteroidManager::isInAsteroidField() { return s_inAsteroidField; }
