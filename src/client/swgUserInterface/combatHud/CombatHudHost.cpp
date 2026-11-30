// CombatHudHost.cpp -- see CombatHudHost.h.
#include "CombatHudHost.h"

#include <cstdio>

namespace
{
    CombatHud::Services s_services;
    std::set<std::string> s_unimplemented;
}

CombatHud::Services &CombatHud::services()
{
    return s_services;
}

void CombatHud::reset()
{
    s_services = Services();
    s_unimplemented.clear();
}

void CombatHud::reportUnimplemented(const char *what)
{
    if (s_unimplemented.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

const std::set<std::string> &CombatHud::unimplementedReports()
{
    return s_unimplemented;
}

void CombatHud::clearUnimplementedReports()
{
    s_unimplemented.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CombatHud::hasPlayer()
{
    if (s_services.hasPlayer)
        return s_services.hasPlayer();
    reportUnimplemented("CombatHud::Services::hasPlayer (Game::getPlayer)");
    return false;
}

bool CombatHud::hasPlayerCreature()
{
    if (s_services.hasPlayerCreature)
        return s_services.hasPlayerCreature();
    reportUnimplemented("CombatHud::Services::hasPlayerCreature (Game::getPlayerCreature)");
    return false;
}

bool CombatHud::isSpace()
{
    if (s_services.isSpace)
        return s_services.isSpace();
    reportUnimplemented("CombatHud::Services::isSpace (Game::isSpace)");
    return false;
}

float CombatHud::getElapsedTime()
{
    if (s_services.getElapsedTime)
        return s_services.getElapsedTime();
    reportUnimplemented("CombatHud::Services::getElapsedTime (Game elapsed time)");
    return 0.0f;
}

bool CombatHud::isProfanityFiltered()
{
    if (s_services.isProfanityFiltered)
        return s_services.isProfanityFiltered();
    reportUnimplemented("CombatHud::Services::isProfanityFiltered (Game::isProfanityFiltered)");
    return false;
}

bool CombatHud::isPlayerInNewbieHall()
{
    if (s_services.isPlayerInNewbieHall)
        return s_services.isPlayerInNewbieHall();
    reportUnimplemented("CombatHud::Services::isPlayerInNewbieHall (parent cell template name)");
    return false;
}

bool CombatHud::isPlayerIncapacitated()
{
    if (s_services.isPlayerIncapacitated)
        return s_services.isPlayerIncapacitated();
    reportUnimplemented("CombatHud::Services::isPlayerIncapacitated (CreatureObject posture)");
    return false;
}

int CombatHud::getPlayerIncapacitationCount()
{
    if (s_services.getPlayerIncapacitationCount)
        return s_services.getPlayerIncapacitationCount();
    reportUnimplemented("CombatHud::Services::getPlayerIncapacitationCount (TangibleObject count +0x378)");
    return 0;
}

CombatHud::ObjectId CombatHud::getPlayerLookAtTarget()
{
    if (s_services.getPlayerLookAtTarget)
        return s_services.getPlayerLookAtTarget();
    reportUnimplemented("CombatHud::Services::getPlayerLookAtTarget (CreatureObject look-at target +0x598)");
    return InvalidObjectId;
}

CombatHud::ObjectId CombatHud::getPlayerPrimaryDefender()
{
    if (s_services.getPlayerPrimaryDefender)
        return s_services.getPlayerPrimaryDefender();
    reportUnimplemented("CombatHud::Services::getPlayerPrimaryDefender (TangibleObject defender list +0x2fc)");
    return InvalidObjectId;
}

bool CombatHud::getIntendedTargetAndCombat(ObjectId &intendedTarget)
{
    if (s_services.getIntendedTargetAndCombat)
        return s_services.getIntendedTargetAndCombat(intendedTarget);
    reportUnimplemented("CombatHud::Services::getIntendedTargetAndCombat");
    intendedTarget = InvalidObjectId;
    return false;
}

bool CombatHud::isPlayerCreature(const void *creature)
{
    if (s_services.isPlayerCreature)
        return s_services.isPlayerCreature(creature);
    reportUnimplemented("CombatHud::Services::isPlayerCreature (Game::getPlayer)");
    return false;
}

CombatHud::ObjectFacts CombatHud::getObjectFacts(ObjectId id)
{
    if (s_services.getObjectFacts)
        return s_services.getObjectFacts(id);
    reportUnimplemented("CombatHud::Services::getObjectFacts (CachedNetworkId::getObject)");
    return ObjectFacts();
}

Unicode::String CombatHud::getObjectLocalizedName(ObjectId id)
{
    if (s_services.getObjectLocalizedName)
        return s_services.getObjectLocalizedName(id);
    reportUnimplemented("CombatHud::Services::getObjectLocalizedName (ClientObject::getLocalizedName)");
    return Unicode::String();
}

bool CombatHud::getShowSystemMessages()
{
    if (s_services.getShowSystemMessages)
        return s_services.getShowSystemMessages();
    reportUnimplemented("CombatHud::Services::getShowSystemMessages (CuiPreferences)");
    return false;
}

float CombatHud::getSystemMessageDuration()
{
    if (s_services.getSystemMessageDuration)
        return s_services.getSystemMessageDuration();
    reportUnimplemented("CombatHud::Services::getSystemMessageDuration (CuiPreferences)");
    return 0.0f;
}

void CombatHud::enqueuePeaceCommand()
{
    if (s_services.enqueuePeaceCommand)
        s_services.enqueuePeaceCommand();
    else
        reportUnimplemented("CombatHud::Services::enqueuePeaceCommand");
}

void CombatHud::addAction(const std::string &name, Action *action)
{
    if (s_services.addAction)
        s_services.addAction(name, action);
    else
        reportUnimplemented("CombatHud::Services::addAction (CuiActionManager::addAction)");
}

void CombatHud::removeAction(Action *action)
{
    if (s_services.removeAction)
        s_services.removeAction(action);
    else
        reportUnimplemented("CombatHud::Services::removeAction (CuiActionManager::removeAction)");
}

void CombatHud::setCommandIcon(UIImage &image, const std::string &commandName)
{
    if (s_services.setCommandIcon)
        s_services.setCommandIcon(image, commandName);
    else
        reportUnimplemented("CombatHud::Services::setCommandIcon (CuiIconManager)");
}

CombatHud::TargetStatusPanel *CombatHud::createStatusPanel(bool space, UIPage &page)
{
    if (s_services.createStatusPanel)
        return s_services.createStatusPanel(space, page);
    reportUnimplemented("CombatHud::Services::createStatusPanel (SwgCuiStatusGround / SwgCuiStatusSpace)");
    return nullptr;
}

void CombatHud::performAction(const std::string &id)
{
    if (s_services.performAction)
        s_services.performAction(id);
    else
        reportUnimplemented("CombatHud::Services::performAction (CuiActionManager::performAction)");
}

bool CombatHud::getTargetingCamera(CameraFrame &frame)
{
    if (s_services.getTargetingCamera)
        return s_services.getTargetingCamera(frame);
    reportUnimplemented("CombatHud::Services::getTargetingCamera (ground scene camera object)");
    return false;
}

float CombatHud::getTargetingRange()
{
    if (s_services.getTargetingRange)
        return s_services.getTargetingRange();
    reportUnimplemented("CombatHud::Services::getTargetingRange (ClientGame targetingRange)");
    return 0.0f;
}

void CombatHud::getTargetScreenCenter(int &x, int &y)
{
    if (s_services.getTargetScreenCenter)
    {
        s_services.getTargetScreenCenter(x, y);
        return;
    }
    reportUnimplemented("CombatHud::Services::getTargetScreenCenter (CuiManager)");
    x = 0;
    y = 0;
}

void CombatHud::findObjectsInSphere(const float center[3], float radius, std::vector<ObjectId> &out)
{
    if (s_services.findObjectsInSphere)
        s_services.findObjectsInSphere(center, radius, out);
    else
        reportUnimplemented("CombatHud::Services::findObjectsInSphere (ClientWorld area scan)");
}

CombatHud::TargetCandidate CombatHud::getTargetCandidate(ObjectId id)
{
    if (s_services.getTargetCandidate)
        return s_services.getTargetCandidate(id);
    reportUnimplemented("CombatHud::Services::getTargetCandidate (TangibleObject of the area scan)");
    return TargetCandidate();
}

bool CombatHud::isTargetSeenFromCamera(ObjectId id)
{
    if (s_services.isTargetSeenFromCamera)
        return s_services.isTargetSeenFromCamera(id);
    reportUnimplemented("CombatHud::Services::isTargetSeenFromCamera (CuiObjectTextManager visibility cache)");
    return false;
}

bool CombatHud::projectTargetToScreen(ObjectId id, int &x, int &y)
{
    if (s_services.projectTargetToScreen)
        return s_services.projectTargetToScreen(id, x, y);
    reportUnimplemented("CombatHud::Services::projectTargetToScreen (CuiObjectTextManager)");
    return false;
}

int CombatHud::getTargetTextHeight(ObjectId id)
{
    if (s_services.getTargetTextHeight)
        return s_services.getTargetTextHeight(id);
    reportUnimplemented("CombatHud::Services::getTargetTextHeight (CuiObjectTextManager)");
    return 0;
}

void CombatHud::setTargetTextHeight(ObjectId id, int height)
{
    if (s_services.setTargetTextHeight)
        s_services.setTargetTextHeight(id, height);
    else
        reportUnimplemented("CombatHud::Services::setTargetTextHeight (CuiObjectTextManager)");
}

bool CombatHud::getTargetAccuracy(ObjectId target, float distance, float &accuracy)
{
    if (s_services.getTargetAccuracy)
        return s_services.getTargetAccuracy(target, distance, accuracy);
    reportUnimplemented("CombatHud::Services::getTargetAccuracy");
    return false;
}

bool CombatHud::isSphereInView(const float center[3], float radius)
{
    if (s_services.isSphereInView)
        return s_services.isSphereInView(center, radius);
    reportUnimplemented("CombatHud::Services::isSphereInView (camera frustum)");
    return false;
}

bool CombatHud::getTargetSphere(ObjectId id, float center[3], float &radius)
{
    if (s_services.getTargetSphere)
        return s_services.getTargetSphere(id, center, radius);
    reportUnimplemented("CombatHud::Services::getTargetSphere (Object)");
    return false;
}

void CombatHud::getCameraClipPlanes(std::vector<ClipPlane> &out)
{
    if (s_services.getCameraClipPlanes)
        s_services.getCameraClipPlanes(out);
    else
        reportUnimplemented("CombatHud::Services::getCameraClipPlanes (camera clip planes)");
}

CombatHud::ObjectId CombatHud::getPlayerCreatureId()
{
    if (s_services.getPlayerCreatureId)
        return s_services.getPlayerCreatureId();
    reportUnimplemented("CombatHud::Services::getPlayerCreatureId (Game::getPlayerCreature, NetworkId)");
    return InvalidObjectId;
}

void CombatHud::getPlayerPosition(float position[3])
{
    if (s_services.getPlayerPosition)
    {
        s_services.getPlayerPosition(position);
        return;
    }
    reportUnimplemented("CombatHud::Services::getPlayerPosition (Game::getPlayerCreature transform)");
    position[0] = position[1] = position[2] = 0.0f;
}

bool CombatHud::getShowWaypointArrows()
{
    if (s_services.getShowWaypointArrows)
        return s_services.getShowWaypointArrows();
    reportUnimplemented("CombatHud::Services::getShowWaypointArrows (CuiPreferences)");
    return false;
}

void CombatHud::getWaypoints(std::vector<WaypointInfo> &out)
{
    if (s_services.getWaypoints)
        s_services.getWaypoints(out);
    else
        reportUnimplemented("CombatHud::Services::getWaypoints (waypoint list)");
}

CuiMediator * CombatHud::createReticle(UIPage &page)
{
    if (s_services.createReticle)
        return s_services.createReticle(page);
    reportUnimplemented("CombatHud::Services::createReticle (SwgCuiReticle)");
    return nullptr;
}
