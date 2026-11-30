// SwgCuiAvatarCreationHelper.cpp -- see SwgCuiAvatarCreationHelper.h.
#include "SwgCuiAvatarCreationHelper.h"

#include "ByteStream.h"
#include "CharacterMessages.h"
#include "CuiCachedAvatarManager.h"
#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "LocalizationManager.h"
#include "Message.h"
#include "Receiver.h"
#include "StringId.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"
#include "Fatal.h"
#include "NetworkId.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace
{
    typedef SwgCuiAvatarCreationHelper Helper;
    typedef MessageDispatch::Transceiver<bool, Helper::Messages::CreationFinished> CreationFinishedTransceiver;
    typedef MessageDispatch::Transceiver<bool, Helper::Messages::Aborted> AbortedTransceiver;
    typedef MessageDispatch::Transceiver<const Unicode::String &, Helper::Messages::RandomNameChanged> RandomNameChangedTransceiver;

    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }
    SwgCuiLoginHost::Services &loginHost() { return SwgCuiLoginHost::services(); }

    // the statics of the original
    MessageDispatch::Receiver *s_listener = nullptr;         // the Listener below
    Helper::CreatureVector *s_pool = nullptr;
    // The active creature is a Watcher<CreatureObject>. Only this active
    // reference watches deletion; the original duplicate pool remains raw.
    struct ActiveCreatureReference
    {
        void *fallback = nullptr;
        void *watcher = nullptr;
        std::function<void *(const void *)> read;
        std::function<void(void *)> destroy;
        ~ActiveCreatureReference() { release(); }
        void *get() const { return watcher ? read(watcher) : fallback; }
        void release()
        {
            if (watcher) destroy(watcher);
            watcher = nullptr;
            read = {};
            destroy = {};
        }
        void set(void *object)
        {
            auto &services = host();
            const bool canWatch = services.createCreatureWatcher && services.getWatchedCreature && services.destroyCreatureWatcher;
            if (get() == object && (watcher || !canWatch || !object)) return;
            release();
            fallback = object;
            if (object && canWatch)
            {
                watcher = services.createCreatureWatcher(object);
                read = services.getWatchedCreature;
                destroy = services.destroyCreatureWatcher;
            }
        }
    } s_creature;
    std::string s_profession;
    std::string s_startingLocation;
    Unicode::String s_biography;
    Unicode::String s_randomName;
    Unicode::String s_automaticName;
    bool s_creatureCustomized = false;
    bool s_automaticFinish = false;
    bool s_lastCreationAutomatic = false;
    bool s_waitingForCreation = false;
    bool s_installed = false;
    CuiMessageBox *s_boxCreate = nullptr;                    // the original's m_messageBox
    CuiMessageBox *s_boxName = nullptr;
    void *s_pedestal = nullptr;

    const char *const kHairSlot = "hair";
    const char *const kDefaultTemplate = "object/creature/player/human_male.iff";
    const char *const kDefaultProfession = "artisan";
    const char *const kPedestalTemplate = "object/tangible/ui/shared_ui_char_cust_pedestal.iff";

    // StringId::localize; without an installed LocalizationManager the id's text itself comes back (tests, early start-up)
    Unicode::String localize(const StringId &id)
    {
        if (!LocalizationManager::isInstalled())
            return Unicode::narrowToWide(id.getText());
        return id.localize();
    }

    // NameErrors::nameApproved (initialised with the table "ui" and the text "name_approved")
    bool isNameApproved(const StringId &id) { return id.getTable() == "ui" && id.getText() == "name_approved"; }

    void send(const GameNetworkMessage &message)                    // GameNetwork::send(message, reliable = true)
    {
        if (loginHost().send)
            loginHost().send(message, true);
        else
            SwgCuiLoginHost::reportUnimplemented("SwgCuiAvatarCreationHelper: GameNetwork::send (SwgCuiLoginHost::Services::send)");
    }

    CuiMessageBox *makeWaitBox(const char *textId)
    {
        CuiMessageBox *const box = CuiMessageBox::createMessageBox(SwgCuiLoginUtil::uiTextUI(textId), nullptr, true, false);
        if (!box)
            return nullptr;
        box->setRunner(true, true);
        if (s_listener)
            box->connectToMessages(*s_listener);
        return box;
    }

    void closeBox(CuiMessageBox *box)
    {
        if (box)
            box->closeMessageBox();
    }

    void destroyCreature(void *creature)
    {
        if (!creature)
            return;
        if (host().destroyCreature)
            host().destroyCreature(creature);
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper: destroyCreature (SwgCuiCreationHost::Services::destroyCreature)");
    }

    // the Listener
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener()                                                  // the three connectToMessage calls
        {
            connectToMessage("ClientCreateCharacterSuccess");
            connectToMessage("ClientCreateCharacterFailed");
            connectToMessage("ClientRandomNameResponse");
        }

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
            const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
            if (message.isType("ClientCreateCharacterSuccess"))
            {
                if (!payload)
                    return;
                Archive::ReadIterator ri = payload->getValue().begin();
                const ClientCreateCharacterSuccess msg(ri);
                Helper::onCompleted(true, msg.getCharacterId());
                return;
            }
            if (message.isType("ClientCreateCharacterFailed"))
            {
                if (!payload)
                    return;
                Archive::ReadIterator ri = payload->getValue().begin();
                const ClientCreateCharacterFailed msg(ri);
                const StringIdWire &wire = msg.getErrorMessage();
                const Unicode::String text = localize(StringId(wire.table, wire.text));
                CuiMessageBox::createInfoBox(SwgCuiLoginUtil::toUIString(text));
                Helper::onCompleted(false, 0);                                             // NetworkId::cms_invalid
                return;
            }
            if (message.isType("ClientRandomNameResponse"))
            {
                if (s_boxName)
                    s_boxName->closeMessageBox();
                if (!payload)
                    return;
                Archive::ReadIterator ri = payload->getValue().begin();
                const ClientRandomNameResponse msg(ri);
                const StringIdWire &wire = msg.getApproval();
                Helper::onRandomNameReceived(msg.getRaceTemplate(), msg.getName(), StringId(wire.table, wire.text));
                return;
            }
            const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            if (!boxMessage)
                return;
            if (message.isType(CuiMessageBox::Messages::CLOSED))
            {
                s_waitingForCreation = false;
                if (boxMessage->getMessageBox() == s_boxCreate)
                    s_boxCreate = nullptr;
                else if (boxMessage->getMessageBox() == s_boxName)
                    s_boxName = nullptr;
            }
            else if (message.isType(CuiMessageBox::Messages::COMPLETED) && dynamic_cast<const CuiMessageBox::CompletedMessage *>(boxMessage) && s_waitingForCreation)
            {
                s_waitingForCreation = false;
                AbortedTransceiver transceiver;
                transceiver.emitMessage(true);
            }
        }
    };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCreationHelper::install()
{
    s_listener = new Listener();
    s_pool = new CreatureVector();
    s_creatureCustomized = false;
    s_installed = true;
    s_startingLocation = host().getDefaultStartLocation ? host().getDefaultStartLocation() : std::string("bestine");     // [ClientGame] defaultStartLocation, "bestine"
}

void SwgCuiAvatarCreationHelper::remove()
{
    delete s_listener;
    s_listener = nullptr;
    delete s_pool;
    s_pool = nullptr;
    s_installed = false;
    if (s_pedestal)
    {
        if (host().destroyObject)
            host().destroyObject(s_pedestal);
        s_pedestal = nullptr;
    }
}

bool SwgCuiAvatarCreationHelper::isInstalled() { return s_installed; }
MessageDispatch::Receiver *SwgCuiAvatarCreationHelper::receiver() { return s_listener; }
void *SwgCuiAvatarCreationHelper::getWaitingBox(int which) { return which == 0 ? static_cast<void *>(s_boxCreate) : static_cast<void *>(s_boxName); }
bool SwgCuiAvatarCreationHelper::isWaitingForCreation() { return s_waitingForCreation; }
int SwgCuiAvatarCreationHelper::getPoolSize() { return s_pool ? static_cast<int>(s_pool->size()) : 0; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAvatarCreationHelper::finishCreation(bool automatic)
{
    void *const creature = getCreature();
    if (s_boxCreate)
        return false;
    if (!creature && !automatic)
    {
        Warning("Cannot finish creation without a creature!");
        return false;
    }

    if (loginHost().getSinglePlayer && loginHost().getSinglePlayer())             // single player selects the scene now
    {
        if (!creature)
            return false;
        const std::string templateName = host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string();
        bool started = false;
        if (host().startScene)
            started = host().startScene(templateName, creature);
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::finishCreation: SwgCuiSceneSelection::startScene (SwgCuiCreationHost::Services::startScene)");
        if (!started)
            return false;
        // the scene now owns the player's creature
        s_pool->erase(std::remove(s_pool->begin(), s_pool->end(), creature), s_pool->end());
        s_creature.set(nullptr);
        purgePool(true);
        return true;
    }

    Unicode::String name;
    std::string customizationString;
    std::string serverTemplateName;
    std::string serverHairObjectTemplateName;
    std::string hairCustomizationString;
    float scaleFactor = 1.0f;

    if (!creature)
    {
        if (s_randomName.empty())
        {
            s_automaticFinish = true;
            requestRandomName(false);
            return false;
        }
        const std::string &avatarName = SwgCuiLoginConfig::get().avatarName;     // ConfigClientGame::getAvatarName
        if (!avatarName.empty())
            name = Unicode::narrowToWide(avatarName);
        else
            name = s_randomName;
        serverTemplateName = kDefaultTemplate;
        if (s_profession.empty())
            setProfession(kDefaultProfession);
        s_lastCreationAutomatic = true;
        s_automaticName = name;
        s_automaticFinish = false;
    }
    else
    {
        s_automaticFinish = false;
        std::string customization;
        const bool haveCustomization = host().getCustomization && host().getCustomization(creature, customization);
        if (!haveCustomization)
            Warning("could not save customizations");
        customizationString = haveCustomization ? customization : std::string();
        serverTemplateName = convertSharedToServer(host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string());
        void *const hair = host().getHairObject ? host().getHairObject(creature) : nullptr;      // dynamic_cast<TangibleObject *>
        if (hair)
        {
            serverHairObjectTemplateName = convertSharedToServer(host().getObjectTemplateName ? host().getObjectTemplateName(hair) : std::string());
            std::string hairCustomization;
            if (host().getCustomization && host().getCustomization(hair, hairCustomization))
                hairCustomizationString = hairCustomization;
            else
                Warning("could not save hair customizations");
        }
        name = host().getObjectName ? host().getObjectName(creature) : Unicode::String();
        scaleFactor = host().getScaleFactor ? host().getScaleFactor(creature) : 1.0f;
        s_lastCreationAutomatic = false;
        s_automaticName.clear();
    }

    const bool useNewbieTutorial = host().getUseNewbieTutorial ? host().getUseNewbieTutorial() : false;
    const ClientCreateCharacter creationMessage(customizationString, name, serverTemplateName, s_startingLocation, serverHairObjectTemplateName, hairCustomizationString,
                                                s_profession, isCreatingJedi(), scaleFactor, s_biography, useNewbieTutorial);
    send(creationMessage);
    s_waitingForCreation = true;
    s_boxCreate = makeWaitBox("avatar_wait_confirm_create");
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void *SwgCuiAvatarCreationHelper::setCreature(void *creature)
{
    void *const old = getCreature();
    // the original pushes any creature that is not in the pool yet, a null one included (has no null test before the find / push_back)
    if (std::find(s_pool->begin(), s_pool->end(), creature) == s_pool->end())
        s_pool->push_back(creature);
    s_creature.set(creature);
    return old;
}

void *SwgCuiAvatarCreationHelper::getCreature() { return s_creature.get(); }

bool SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable(void *creature)
{
    if (host().areAllDetailLevelsAvailable)
        return host().areAllDetailLevelsAvailable(creature);
    SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable (SwgCuiCreationHost::Services::areAllDetailLevelsAvailable)");
    return true;
}

void *SwgCuiAvatarCreationHelper::duplicateCreature(const void *base)
{
    if (!host().createCreatureLike)
    {
        SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::duplicateCreature (SwgCuiCreationHost::Services::createCreatureLike)");
        return nullptr;
    }
    void *const creature = host().createCreatureLike(base);
    if (creature)
    {
        if (host().setScaleFactor && host().getScaleFactor)
            host().setScaleFactor(creature, host().getScaleFactor(base));
        // creature->alter(random * 1.3504178e-09 + 0.1): a value between 0.1 and 3.0 seconds
        const float alterBySeconds = host().randomReal ? host().randomReal(0.1f, 3.0f) : 0.1f;
        if (host().alterCreature && host().alterCreature(creature, alterBySeconds) && host().concludeCreature)
            host().concludeCreature(creature);
        areAllDetailLevelsAvailable(creature);
    }
    return creature;
}

void *SwgCuiAvatarCreationHelper::duplicateCreatureWithClothesAndCustomization(const void *base)
{
    void *const creature = duplicateCreature(base);
    if (creature)
    {
        // the copy gets a client side network id before anything goes into its slots (this function does not copy the name of `base`)
        if (host().assignClientNetworkId)
            host().assignClientNetworkId(creature);
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::duplicateCreatureWithClothesAndCustomization: the client network id (SwgCuiCreationHost::Services::assignClientNetworkId)");
        // the customization string of `base` is loaded into the copy's customization data
        std::string customization;
        if (host().getCustomization && host().loadCustomization && host().getCustomization(base, customization))
            host().loadCustomization(creature, customization);
        if (host().copyClothes)
            host().copyClothes(const_cast<void *>(base), creature);               // the wearable data loop and the hair customization copy
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::duplicateCreatureWithClothesAndCustomization: the wearables / hair loop (SwgCuiCreationHost::Services::copyClothes)");
    }
    return creature;
}

const std::string &SwgCuiAvatarCreationHelper::getProfession() { return s_profession; }
void SwgCuiAvatarCreationHelper::setProfession(const std::string &profession) { s_profession = profession; }
const std::string &SwgCuiAvatarCreationHelper::getStartingPlanet() { return s_startingLocation; }
void SwgCuiAvatarCreationHelper::setStartingPlanet(const std::string &planet) { s_startingLocation = planet; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCreationHelper::purgeExtraPoolMembers()
{
    void *const base = getCreature();
    if (!base)
        return;
    s_pool->erase(std::remove(s_pool->begin(), s_pool->end(), base), s_pool->end());
    for (size_t i = 0; i < s_pool->size(); ++i)
        if ((*s_pool)[i])
            destroyCreature((*s_pool)[i]);
    s_pool->clear();
    s_pool->push_back(base);
}

void SwgCuiAvatarCreationHelper::getCreaturesFromPool(CreatureVector &creatures, int count)
{
    creatures.clear();
    if (s_pool->empty())
    {
        Warning("Can't request creatures from pool until there is at least one within it.");
        return;
    }
    creatures.reserve(static_cast<size_t>(count));
    s_pool->reserve(static_cast<size_t>(count));
    void *const base = getCreature();
    for (int i = 0; i < count; ++i)
    {
        if (static_cast<int>(s_pool->size()) <= i)
        {
            void *const duplicate = duplicateCreature(base);
            s_pool->push_back(duplicate);
        }
        void *const creature = (*s_pool)[static_cast<size_t>(i)];
        if (creature != base && creature)
        {
            if (host().copyHair)
                host().copyHair(base, creature);
            if (host().getObjectName && host().setObjectName)
                host().setObjectName(creature, host().getObjectName(base));
            std::string customization;
            if (host().getCustomization && host().setCustomization && host().getCustomization(base, customization))
                host().setCustomization(creature, customization);
            if (host().setScaleFactor && host().getScaleFactor)
                host().setScaleFactor(creature, host().getScaleFactor(base));
            if (host().copyObjectScale)
                host().copyObjectScale(creature, base);
        }
        if (creature && host().resetRotateTranslate)
            host().resetRotateTranslate(creature);
        creatures.push_back(creature);
    }
}

void SwgCuiAvatarCreationHelper::purgePool(bool andThePedestalToo)
{
    for (size_t i = 0; i < s_pool->size(); ++i)
        if ((*s_pool)[i])
            destroyCreature((*s_pool)[i]);
    s_pool->clear();
    s_creature.set(nullptr);
    s_profession.clear();
    s_randomName.clear();
    setBiography(Unicode::String());
    if (s_pedestal && andThePedestalToo)
    {
        if (host().destroyObject)
            host().destroyObject(s_pedestal);
        s_pedestal = nullptr;
    }
}

void SwgCuiAvatarCreationHelper::onCompleted(bool success, int64_t networkId)
{
    void *const creature = getCreature();
    if (success && creature)
    {
        const bool changeId = host().getCreatureNetworkId && host().setCreatureNetworkId;
        const int64_t oldId = changeId ? host().getCreatureNetworkId(creature) : 0;
        if (changeId) host().setCreatureNetworkId(creature, networkId);
        // the original gives the creature the new network id while it saves and registers it, then restores the old id
        const std::string templateName = host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string();
        const Unicode::String name = host().getObjectName ? host().getObjectName(creature) : Unicode::String();
        std::string account = loginHost().getLoginUserName ? loginHost().getLoginUserName() : std::string();
        const std::string cluster = host().getCentralServerName ? host().getCentralServerName() : std::string();
        const NetworkId id(networkId);
        if (!CuiCachedAvatarManager::save(creature, std::string(), id, account, cluster))
            Warning("Unable to save avatar");
        CuiLoginManager::addAvatar(name, templateName, id);
        if (changeId) host().setCreatureNetworkId(creature, oldId);
    }
    if (s_boxCreate)
        s_boxCreate->closeMessageBox();
    if (s_boxName)
        s_boxName->closeMessageBox();
    CreationFinishedTransceiver transceiver;
    transceiver.emitMessage(success);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCreationHelper::requestRandomName(bool showDialog)
{
    void *const creature = getCreature();
    std::string templateName;
    if (!s_automaticFinish)
    {
        if (!creature)
        {
            Warning("need a creature for that");
            return;
        }
        if (s_boxName)
            s_boxName->closeMessageBox();
        if (showDialog)
            s_boxName = makeWaitBox("avatar_wait_random_name");
        templateName = convertSharedToServer(host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string());
    }
    else
        templateName = kDefaultTemplate;
    const ClientRandomNameRequest request(templateName);
    send(request);
}

const Unicode::String &SwgCuiAvatarCreationHelper::getRandomName() { return s_randomName; }

void SwgCuiAvatarCreationHelper::onRandomNameReceived(const std::string &serverTemplateName, const Unicode::String &name, const StringId &errorMessage)
{
    if (s_boxName)
        s_boxName->closeMessageBox();
    RandomNameChangedTransceiver changed;
    if (s_automaticFinish)
    {
        s_randomName = name;
        finishCreation(true);
        return;
    }
    void *const creature = getCreature();
    if (!creature)
    {
        s_randomName.clear();
        changed.emitMessage(name);
        return;
    }
    const std::string creatureServerTemplate = convertSharedToServer(host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string());
    if (creatureServerTemplate != serverTemplateName)
    {
        Warning("Received random name '%s' for template '%s' but current template is '%s'", Unicode::wideToNarrow(name).c_str(), serverTemplateName.c_str(), creatureServerTemplate.c_str());
        s_randomName.clear();
        return;
    }
    if (!isNameApproved(errorMessage))
    {
        Warning("Received name error '%s' for template '%s' but current template is '%s'", Unicode::wideToNarrow(localize(errorMessage)).c_str(), serverTemplateName.c_str(),
             creatureServerTemplate.c_str());
        s_randomName.clear();
        return;
    }
    if (name.empty())
    {
        Warning("Received empty name");
        return;
    }
    s_randomName = name;
    changed.emitMessage(name);
}

bool SwgCuiAvatarCreationHelper::getCreatureCustomized() { return s_creatureCustomized; }
void SwgCuiAvatarCreationHelper::setCreatureCustomized(bool b) { s_creatureCustomized = b; }
void SwgCuiAvatarCreationHelper::setBiography(const Unicode::String &biography) { s_biography = biography; }
const Unicode::String &SwgCuiAvatarCreationHelper::getBiography() { return s_biography; }

bool SwgCuiAvatarCreationHelper::wasLastCreationAutomatic(Unicode::String &name)
{
    if (!s_lastCreationAutomatic)
        return false;
    name = s_automaticName;
    return true;
}

void *SwgCuiAvatarCreationHelper::getPedestal()
{
    if (!s_pedestal)
    {
        if (host().createPedestal)
            s_pedestal = host().createPedestal(kPedestalTemplate);               // AsynchronousLoader off, AsynchronousLoader on, endBaselines
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper::getPedestal (SwgCuiCreationHost::Services::createPedestal)");
    }
    return s_pedestal;
}

float SwgCuiAvatarCreationHelper::getPedestalOffsetFromTop() { return -0.102509f; }

bool SwgCuiAvatarCreationHelper::isCreatingJedi() { return SwgCuiLoginHost::getJediOnlyCharacterCreation(); }
void SwgCuiAvatarCreationHelper::setCreatingJedi(bool b) { SwgCuiLoginHost::setJediOnlyCharacterCreation(b); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    // the wait loop both music functions end with: alter the audio by the real time that passed and sleep 5 ms, until `seconds` have passed (`atLeastOnce`: do / while)
    void waitAlteringAudio(float seconds, bool atLeastOnce)
    {
        SwgCuiCreationHost::Services &services = host();
        if (!services.getElapsedSeconds)
        {
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarCreationHelper: PerformanceTimer / Audio::alter wait loop (SwgCuiCreationHost::Services::getElapsedSeconds)");
            return;
        }
        float waitTimer = 0.0f;                                                  // a float local in the original, stored after every addition
        double last = services.getElapsedSeconds();
        bool first = true;
        while ((first && atLeastOnce) || waitTimer < seconds)
        {
            first = false;
            const double now = services.getElapsedSeconds();
            const float dt = static_cast<float>(now - last);
            last = now;
            waitTimer += dt;
            if (services.audioAlter)
                services.audioAlter(dt);
            if (services.sleepMs)
                services.sleepMs(5);                                             // Sleep(5)
        }
    }
}

void SwgCuiAvatarCreationHelper::restartMusic(bool onlyIfNotPlaying)
{
    SwgCuiCreationHost::Services &services = host();
    if (!onlyIfNotPlaying || !(services.isMusicPlaying && services.isMusicPlaying()))
    {
        if (services.stopMusicSound)
            services.stopMusicSound(1.0f);
    }
    waitAlteringAudio(1.0f, true);
}

void SwgCuiAvatarCreationHelper::stopMusic(float fadeout, bool restartMainMusic)
{
    SwgCuiCreationHost::Services &services = host();
    if (services.stopMusicSound)
        services.stopMusicSound(fadeout);
    if (restartMainMusic && services.restartMainMusic)
        services.restartMainMusic(true);
    if (0.0f < fadeout)
        waitAlteringAudio(fadeout, true);
}

std::string SwgCuiAvatarCreationHelper::convertSharedToServer(const std::string &objectTemplateName)
{
    // the original searches "shared_" and joins substr(0, pos) with substr(pos + 7); without a hit pos is npos (0xffffffff on x86), so the second part is
    // substr(6) of the whole name: the quirk is kept (the 32 bit arithmetic is reproduced)
    const size_t found = objectTemplateName.find("shared_");
    const uint32_t pos = found == std::string::npos ? 0xffffffffu : static_cast<uint32_t>(found);
    const uint32_t second = pos + 7u;
    const std::string head = pos == 0xffffffffu ? objectTemplateName : objectTemplateName.substr(0, pos);
    const std::string tail = second > objectTemplateName.size() ? std::string() : objectTemplateName.substr(second);
    return head + tail;
}
