// GroundSceneReceiver.cpp -- see GroundSceneReceiver.h.
#include "GroundSceneReceiver.h"

#include "ByteStream.h"
#include "ClientLoginMessages.h"
#include "ClientEffectMessages.h"
#include "ClientObject.h"
#include "CoreDiag.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GameMusicManager.h"
#include "GroundEnvironment.h"
#include "IntangibleObject.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Os.h"
#include "TangibleObject.h"
#include "TerrainObject.h"
#include "Vector.h"
#include "WeatherManager.h"

#include <cmath>
#include <ctime>
#include <utility>

GroundSceneReceiver::Services &GroundSceneReceiver::services()
{
    static Services s;
    return s;
}

GroundSceneReceiver::GroundSceneReceiver(const std::function<void(int)> &setServerTimeOffset, const std::function<void(const std::string &)> &newbieTutorialRequest,
                                         const SceneBranches &branches)
: MessageDispatch::Receiver(), m_setServerTimeOffset(setServerTimeOffset), m_newbieTutorialRequest(newbieTutorialRequest), m_branches(branches)
{
    connectToMessage("ServerTimeMessage");
    connectToMessage("ServerWeatherMessage");
    connectToMessage("UpdatePvpStatusMessage");
    connectToMessage("PlayMusicMessage");
    connectToMessage("ClientOpenContainerMessage");
    connectToMessage("LogoutMessage");
    connectToMessage("LaunchBrowserMessage");
    connectToMessage("NewbieTutorialRequest");       // the init list of (handles it)
    connectToMessage("CmdSceneReady");
    connectToMessage("CreateClientPathMessage");
    connectToMessage("DestroyClientPathMessage");
    connectToMessage("IsFlattenedTheaterMessage");
}

float GroundSceneReceiver::computeTimeOfDay(int64_t galacticTime, float environmentCycleTime)
{
    // fild qword / fld cycle / _CIfmod / fstp dword: the remainder of the exact 64 bit integer by the float cycle, rounded to a float; then
    // again and fdivr: remainder / cycle in single precision
    const float remainder = static_cast<float>(std::fmod(static_cast<double>(galacticTime), static_cast<double>(environmentCycleTime)));
    return remainder / environmentCycleTime;
}

void GroundSceneReceiver::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    // LogoutMessage does not read the message
    if (message.isType("LogoutMessage"))
    {
        if (Game::hooks().disconnectFromCluster)
            Game::hooks().disconnectFromCluster();
        else
            CoreDiag::unimplementedOnce("GroundScene LogoutMessage: Game::Hooks::disconnectFromCluster (CuiLoginManager::disconnectFromCluster) is not bound");
        Game::cleanupScene();
        return;
    }

    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    if (!envelope)
        return;
    try
    {
        if (message.isType("ServerTimeMessage"))
        {
            TerrainObject *const terrain = TerrainObject::getInstance();
            if (!terrain)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ServerTimeMessage time(ri);
            const int64_t galacticTime = time.getValue();
            // `sub edi, eax` -- the low 32 bits of the time minus time(NULL), a wrapping 32 bit subtraction (no signed overflow)
            if (m_setServerTimeOffset)
                m_setServerTimeOffset(static_cast<int>(static_cast<uint32_t>(galacticTime & 0xffffffff) - static_cast<uint32_t>(std::time(0))));
            terrain->setTime(computeTimeOfDay(galacticTime, terrain->getEnvironmentCycleTime()), false);
        }
        else if (message.isType("ServerWeatherMessage"))
        {
            if (!TerrainObject::getInstance())
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ServerWeatherMessage weather(ri);
            const NetworkVector &wind = weather.getWind();
            WeatherManager::setNormalizedWindVelocity_w(Vector(wind.x, wind.y, wind.z));
            GroundEnvironment::setWeatherIndex(weather.getWeatherId());
        }
        else if (message.isType("UpdatePvpStatusMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const UpdatePvpStatusMessage status(ri);
            Object *const object = NetworkIdManager::getObjectById(NetworkId(status.getObjectId()));
            if (TangibleObject *const tangible = dynamic_cast<TangibleObject *>(object))
                tangible->setPvpStatus(status.getFlags(), status.getFactionCrc());                   // +0x3a0 / +0x3a4
        }
        else if (message.isType("PlayMusicMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const PlayMusicMessage music(ri);
            if (music.getSoundId() == 0)
                GameMusicManager::setMusicTrackOverride(music.getFileName().c_str());
            else
                GameMusicManager::setSoundTrackOverride(music.getFileName().c_str());
        }
        else if (message.isType("LaunchBrowserMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const GenericValueTypeMessage<std::string> browse("LaunchBrowserMessage", ri);
            if (services().openUrl)
                services().openUrl(browse.getValue());
            else
                Os::openURL(browse.getValue().c_str());
        }
        else if (message.isType("NewbieTutorialRequest"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const NewbieTutorialRequest request(ri);
            if (m_newbieTutorialRequest)
                m_newbieTutorialRequest(request.getRequest());
        }
        else if (message.isType("CmdSceneReady"))
        {
            if (m_branches.serverSceneReady)
                m_branches.serverSceneReady();
        }
        else if (message.isType("CreateClientPathMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const CreateClientPathMessage path(ri);
            std::vector<Vector> points;
            const std::vector<NetworkVector> &list = path.getPointList();
            points.reserve(list.size());
            for (size_t i = 0; i < list.size(); ++i)
                points.push_back(Vector(list[i].x, list[i].y, list[i].z));
            if (m_branches.createClientPath)
                m_branches.createClientPath(points);
        }
        else if (message.isType("DestroyClientPathMessage"))
        {
            if (m_branches.destroyClientPath)
                m_branches.destroyClientPath();
        }
        else if (message.isType("IsFlattenedTheaterMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const GenericValueTypeMessage<std::pair<NetworkId, bool> > flattened("IsFlattenedTheaterMessage", ri);
            IntangibleObject *const target = dynamic_cast<IntangibleObject *>(NetworkIdManager::getObjectById(flattened.getValue().first));
            if (target && flattened.getValue().second)
                target->makeFlattenedTheater();
        }
        else if (message.isType("ClientOpenContainerMessage"))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ClientOpenContainerMessage open(ri);
            Object *const object = NetworkIdManager::getObjectById(NetworkId(open.getContainerId()));
            ClientObject *const clientObject = object ? object->asClientObject() : 0;
            if (clientObject)
            {
                if (services().openContainer)
                    services().openContainer(*clientObject, open.getSlotName());
                else
                    CoreDiag::unimplementedOnce("GroundScene ClientOpenContainerMessage: CuiInventoryManager::handleItemOpen is not bound");
            }
        }
    }
    catch (const Archive::ReadException &)
    {
        // the original's message constructors throw out of the dispatch; a malformed message is dropped here
    }
}
