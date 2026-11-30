// AuctionManagerClientBinding.cpp -- see AuctionManagerClientBinding.h.
#include "AuctionManagerClientBinding.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientObjectServices.h"
#include "CuiAuctionManager.h"
#include "CuiStringVariablesManager.h"
#include "CustomizationData.h"
#include "Game.h"
#include "GameNetwork.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "TextManager.h"
#include "UnicodeUtils.h"

namespace
{
    AuctionManagerClientBinding s_binding;
    bool s_installed = false;
}

AuctionManagerClientBinding &AuctionManagerClientBinding::get() { return s_binding; }

void AuctionManagerClientBinding::install()
{
    if (s_installed)
        return;
    s_installed = true;
    AuctionManagerClient::setHost(&s_binding);
    AuctionManagerClient::install();
    CuiAuctionManager::install();
}

void AuctionManagerClientBinding::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    CuiAuctionManager::remove();
    AuctionManagerClient::remove();
    AuctionManagerClient::setHost(nullptr);
}

bool AuctionManagerClientBinding::getSinglePlayer() { return Game::getSinglePlayer(); }

bool AuctionManagerClientBinding::getPlayerId(NetworkId &id)
{
    const Object *const player = Game::getPlayer();
    if (!player)
        return false;
    id = player->getNetworkId();
    return true;
}

std::string AuctionManagerClientBinding::getSceneId() { return Game::getSceneId(); }

void AuctionManagerClientBinding::sendNetworkMessage(const GameNetworkMessage &message, bool reliable)
{
    if (!GameNetwork::isInstalled())                                                                   // a replay run has no GameNetwork (the original always has one)
        return;
    GameNetwork::send(message, reliable);
}

bool AuctionManagerClientBinding::isProfanityFiltered() { return Game::isProfanityFiltered(); }      // Game keeps the flag

Unicode::String AuctionManagerClientBinding::filterText(const Unicode::String &text) { return TextManager::filterText(text); }

bool AuctionManagerClientBinding::getMarketObjectName(const NetworkId &marketObjectId, std::string &name)
{
    const CachedNetworkId cached(marketObjectId);
    const ClientObject *const object = dynamic_cast<const ClientObject *>(cached.getObject());
    if (!object)
        return false;
    name = Unicode::wideToNarrow(object->getLocalizedName());
    return true;
}

// the part before the Warning "Could not create auction object for [%s]": the previous state of the asynchronous loader is read, the loader is disabled
// for the creation and enabled again when it was enabled; the object comes straight from the template
ClientObject *AuctionManagerClientBinding::createObject(const std::string &templateName)
{
    const bool asynchronousLoaderWasEnabled = ClientObjectHost::get().asynchronousLoaderIsEnabled();
    ClientObjectHost::get().asynchronousLoaderDisable();
    Object *const object = ObjectTemplate::createObject(templateName.c_str());
    if (asynchronousLoaderWasEnabled)
        ClientObjectHost::get().asynchronousLoaderEnable();
    if (!object)
        return nullptr;
    ClientObject *const clientObject = object->asClientObject();
    if (!clientObject)
        delete object;                                                                                 // not a client object: the original would have used it as one
    return clientObject;
}

void AuctionManagerClientBinding::setObjectName(ClientObject *object, const Unicode::String &name)
{
    if (object)
        object->setObjectName(name);
}

// dynamic_cast<TangibleObject *>, TangibleObject::fetchCustomizationData, CustomizationData::loadLocalDataFromString and release
void AuctionManagerClientBinding::loadCustomization(ClientObject *object, const std::string &appearanceString)
{
    TangibleObject *const tangible = dynamic_cast<TangibleObject *>(object);
    if (!tangible)
        return;
    if (CustomizationData *const data = TangibleCustomization::fetchCustomizationData(*tangible))
    {
        data->loadLocalDataFromString(appearanceString);
        data->release();
    }
}

// the virtual at +0x7c (slot 31)
void AuctionManagerClientBinding::endBaselines(ClientObject *object)
{
    if (object)
        object->endBaselines();
}

void AuctionManagerClientBinding::destroyObject(ClientObject *object)
{
    delete object;                                                                                     // the object destructor (the watcher is nulled by ~Object)
}

Unicode::String AuctionManagerClientBinding::process(const StringId &id, const Unicode::String &a, const Unicode::String &b, const Unicode::String &c, int digitInteger, float digitFloat)
{
    Unicode::String result;
    if (digitInteger == 0 && digitFloat == 0.0f)
        CuiStringVariablesManager::process(id, a, b, c, result);
    else
        CuiStringVariablesManager::process(id, a, b, c, digitInteger, digitFloat, result);
    return result;
}

void AuctionManagerClientBinding::handleItemRetrieve(const NetworkId &itemId) { CuiAuctionManager::handleItemRetrieve(itemId); }
