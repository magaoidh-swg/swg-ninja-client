// Application services of character creation. Original routines: skill summary
// attribute summary
// preferences, scene/HUD and audio calls named below.
#include "CreationFlowBindings.h"
#include "AsynchronousLoader.h"
#include "CreationPlayerBindings.h"
#include "CreationPreviewBindings.h"
#include "CreationCustomizationBindings.h"
#include "CreationNetworkBindings.h"
#include "CreationPresentationBindings.h"
#include "CuiAvatarViewerBindings.h"
#include "Audio.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "ObjectTemplateList.h"
#include "CuiCreatureAttributeTable.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiPreferences.h"
#include "CuiSkillManager.h"
#include "CuiSoundManager.h"
#include "Game.h"
#include "GameNetwork.h"
#include "NetworkId.h"
#include "PerformanceTimer.h"
#include "Random.h"
#include "SkillObject.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiHudFactory.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIEventCallback.h"
#include "UIList.h"
#include "UIPage.h"
#include "UIText.h"
#include "Unicode.h"
#include <windows.h>

namespace
{
    bool s_installed = false;
    SwgCuiCreationHost::Services s_previous;
    SwgCuiCustomizationHost::Services s_previousCustomization;
    // the hosts as they were before install bound anything (bindCreationHosts and the sub-bindings overwrite many hooks): remove restores them whole
    SwgCuiCreationHost::Services s_beforeInstall;
    SwgCuiCustomizationHost::Services s_beforeInstallCustomization;
    PerformanceTimer s_timer;

    // The original summary mediator retains a list and a description text. It
    // lists the creature's actual SkillObjects and localizes selection changes.
    class CreatureSkillsList : public CuiMediator, public UIEventCallback
    {
    public:
        explicit CreatureSkillsList(UIPage &page) : CuiMediator("CuiCreatureSkillsList", page), m_list(nullptr), m_text(nullptr)
        {
            getCodeDataObject(TUIList, m_list, "list", false);
            getCodeDataObject(TUIText, m_text, "text", false);
        }
        void updateCreature(const CreatureObject &creature)
        {
            UIDataSource *data = m_list->GetDataSource();
            if (!data) { m_list->SetDataSource(new UIDataSource); data = m_list->GetDataSource(); }
            data->Clear();
            for (const SkillObject *skill : creature.getSkills())
                if (skill)
                {
                    UIData *row = new UIData;
                    row->SetName(skill->getSkillName());
                    Unicode::String text;
                    CuiSkillManager::localizeSkillName(skill->getSkillName(), text);
                    row->SetProperty(UIList::DataProperties::LOCALTEXT, UIString(text.begin(), text.end()));
                    data->AddChild(row);
                }
            m_list->SelectRow(0);
        }
        void OnGenericSelectionChanged(UIWidget *context) override
        {
            if (context != m_list) return;
            const UIData *row = m_list->GetDataAtRow(m_list->GetLastSelectedRow());
            if (!row) return;
            Unicode::String text;
            CuiSkillManager::localizeSkillDescription(row->GetName(), text);
            m_text->SetLocalText(UIString(text.begin(), text.end()));
            m_text->SetPreLocalized(true);
        }
    protected:
        ~CreatureSkillsList() override = default;
        void performActivate() override { m_list->AddCallback(this); m_list->SelectRow(0); m_list->SelectRow(-1); }
        void performDeactivate() override { m_list->RemoveCallback(this); }
    private:
        UIList *m_list;
        UIText *m_text;
    };
}

void CreationFlowBindings::install(const ConfigFile &config, const TreeFile *files)
{
    if (s_installed) return;
    s_beforeInstall = SwgCuiCreationHost::services();
    s_beforeInstallCustomization = SwgCuiCustomizationHost::services();
    CuiAvatarViewerBindings::setFiles(files);
    CuiAvatarViewerBindings::bindCreationHosts();
    CreationPlayerBindings::install(config);
    CreationPreviewBindings::install();
    CreationCustomizationBindings::install();
    CreationNetworkBindings::install();
    CreationPresentationBindings::install();
    auto &h = SwgCuiCreationHost::services();
    // the asynchronous loader is off while the creation screens create their objects, as in the original
    //   getPedestal: isEnabled, disable, ObjectTemplate::createObject, enable when it was enabled, then endBaselines
    //            (vtable +0x7c) OUTSIDE the bracket -- so the hook creates the object itself instead of wrapping the preview binding's (which ends the baselines too)
    //   duplicateCreature: the same bracket around the whole duplicate -- the object, its controller and baselines, the scale, the alter / conclude and the
    //            detail level test, which SwgCuiAvatarCreationHelper::duplicateCreature calls last: the bracket opens in createCreatureLike and closes after that test
    {
        static bool s_duplicateOpen = false;
        static bool s_duplicateWasEnabled = false;
        if (h.createPedestal)
            h.createPedestal = [](const std::string &name) -> void * {
                const bool wasEnabled = AsynchronousLoader::isEnabled();
                AsynchronousLoader::disable();
                Object *const pedestal = ObjectTemplateList::createObject(name);
                if (wasEnabled)
                    AsynchronousLoader::enable();
                if (ClientObject *const client = dynamic_cast<ClientObject *>(pedestal))
                    client->endBaselines();                                        // vtable +0x7c
                return pedestal;
            };
        const std::function<void *(const void *)> createCreatureLike = h.createCreatureLike;
        const std::function<bool(void *)> areAllDetailLevelsAvailable = h.areAllDetailLevelsAvailable;
        if (createCreatureLike && areAllDetailLevelsAvailable)
        {
            h.createCreatureLike = [createCreatureLike](const void *base) -> void * {
                const bool wasEnabled = AsynchronousLoader::isEnabled();
                AsynchronousLoader::disable();
                void *const creature = createCreatureLike(base);
                if (!creature)
                {
                    if (wasEnabled)
                        AsynchronousLoader::enable();
                    return nullptr;
                }
                s_duplicateOpen = true;
                s_duplicateWasEnabled = wasEnabled;
                return creature;
            };
            h.areAllDetailLevelsAvailable = [areAllDetailLevelsAvailable](void *creature) -> bool {
                const bool available = areAllDetailLevelsAvailable(creature);
                if (s_duplicateOpen)
                {
                    s_duplicateOpen = false;
                    if (s_duplicateWasEnabled)
                        AsynchronousLoader::enable();
                }
                return available;
            };
        }
    }
    s_previous = h;
    auto &u = SwgCuiCustomizationHost::services();
    s_previousCustomization = u;
    u.playSound = &CuiSoundManager::play;
    h.creatureWidgetCreate = [](void *page, bool skills) -> void * {
        if (!page) return nullptr;
        CuiMediator *mediator = skills ? static_cast<CuiMediator *>(new CreatureSkillsList(*static_cast<UIPage *>(page)))
                                      : static_cast<CuiMediator *>(new CuiCreatureAttributeTable(*static_cast<UIPage *>(page)));
        mediator->fetch(); return mediator;
    };
    h.creatureWidgetRelease = [](void *p) { if (p) static_cast<CuiMediator *>(p)->release(); };
    h.creatureWidgetActivate = [](void *p) { if (p) static_cast<CuiMediator *>(p)->activate(); };
    h.creatureWidgetDeactivate = [](void *p) { if (p) static_cast<CuiMediator *>(p)->deactivate(); };
    h.creatureWidgetSetPageVisible = [](void *p, bool visible) { if (p) static_cast<CuiMediator *>(p)->getPage().SetVisible(visible); };
    h.creatureAttributesSetFlag = [](void *p, bool b) { if (auto *table = p ? dynamic_cast<CuiCreatureAttributeTable *>(static_cast<CuiMediator *>(p)) : nullptr) table->setShowMaximum(b); };
    h.creatureWidgetUpdate = [](void *p, void *o) {
        if (!p || !o) return;
        CuiMediator *widget = static_cast<CuiMediator *>(p);
        const CreatureObject &creature = *static_cast<CreatureObject *>(o);
        if (auto *skills = dynamic_cast<CreatureSkillsList *>(widget)) skills->updateCreature(creature);
        else if (auto *table = dynamic_cast<CuiCreatureAttributeTable *>(widget))
        {
            CuiCreatureAttributeTable::Values values = {};
            for (int i=0; i<CuiCreatureAttributeTable::AttributeCount; ++i)
            {
                values.value[i]=creature.getAttribute(i); values.maximum[i]=creature.getMaxAttribute(i);
                values.wounds[i]=creature.getAttributeWound(i); values.unmodifiedMaximum[i]=creature.getUnmodifiedMaxAttribute(i);
                values.encumbrance[i]=creature.getAttributeBonus(i);
            }
            table->update(values);
        }
    };
    h.getUseNewbieTutorial = &CuiPreferences::getUseNewbieTutorial;
    h.setUseNewbieTutorial = &CuiPreferences::setUseNewbieTutorial;
    h.getCentralServerName = []() { return GameNetwork::getCentralServerName(); };
    h.enqueueCommand = [](uint32_t crc, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, NetworkId(), params); };
    h.hasScene = &Game::hasScene;
    h.activateCurrentHud = []() { CuiMediator *hud=SwgCuiHudFactory::getHud(); if (!hud) return false; hud->activate(); return true; };
    h.exitGame = &CuiManager::exitGame;
    h.activateMediator = [](const char *name) { CuiMediatorFactory::activate(name, nullptr, true); };
    s_timer.start();
    h.getElapsedSeconds = []() { return static_cast<double>(s_timer.getSplitTime()); };
    h.sleepMs = [](int milliseconds) { Sleep(static_cast<DWORD>(milliseconds)); };
    // The original creation SoundId is default-constructed and never
    // assigned; preserve its empty id, rather than stopping the main-menu music.
    h.isMusicPlaying = []() { return Audio::isSoundPlaying(SoundId()); };
    h.stopMusicSound = [](float fade) { Audio::stopSound(SoundId(), fade); };
    h.audioAlter = [](float delta) { Audio::alter(delta, nullptr); };
    h.restartMainMusic = &CuiManager::restartMusic;
    h.randomReal = [](float lo, float hi) { return Random::randomReal(lo, hi); };
    for (const std::string &missing : CuiAvatarViewerBindings::getUnboundCreationHooks())
        SwgCuiCreationHost::unimplemented(missing.c_str());
    s_installed = true;
}

void CreationFlowBindings::remove()
{
    if (!s_installed) return;
    auto &h=SwgCuiCreationHost::services();
#define RESTORE(name) h.name=s_previous.name
    RESTORE(creatureWidgetCreate); RESTORE(creatureWidgetRelease); RESTORE(creatureWidgetActivate); RESTORE(creatureWidgetDeactivate);
    RESTORE(creatureWidgetSetPageVisible); RESTORE(creatureAttributesSetFlag); RESTORE(creatureWidgetUpdate);
    RESTORE(getUseNewbieTutorial); RESTORE(setUseNewbieTutorial); RESTORE(getCentralServerName); RESTORE(enqueueCommand);
    RESTORE(hasScene); RESTORE(activateCurrentHud); RESTORE(exitGame); RESTORE(activateMediator);
    RESTORE(getElapsedSeconds); RESTORE(sleepMs); RESTORE(isMusicPlaying); RESTORE(stopMusicSound); RESTORE(audioAlter); RESTORE(restartMainMusic); RESTORE(randomReal);
#undef RESTORE
    s_previous=SwgCuiCreationHost::Services();
    SwgCuiCustomizationHost::services().playSound=s_previousCustomization.playSound;
    s_previousCustomization=SwgCuiCustomizationHost::Services();
    CreationPresentationBindings::remove();
    CreationNetworkBindings::remove();
    CreationCustomizationBindings::remove();
    CreationPreviewBindings::remove();
    CreationPlayerBindings::remove();
    // the hooks bindCreationHosts set (and any a sub-binding left) go back to what the caller had before install
    SwgCuiCreationHost::services() = s_beforeInstall;
    SwgCuiCustomizationHost::services() = s_beforeInstallCustomization;
    s_beforeInstall = SwgCuiCreationHost::Services();
    s_beforeInstallCustomization = SwgCuiCustomizationHost::Services();
    s_installed=false;
}
bool CreationFlowBindings::isInstalled() { return s_installed; }
void CreationFlowBindings::transition(const std::string &from, const std::string &to)
{
    // CuiTransition: target activation precedes source deactivation.
    CuiMediatorFactory::activate(to.c_str(), nullptr, true);
    CuiMediatorFactory::deactivate(from.c_str(), true);
}
