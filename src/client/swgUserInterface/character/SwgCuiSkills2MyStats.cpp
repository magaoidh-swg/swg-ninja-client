// SwgCuiSkills2MyStats.cpp -- see SwgCuiSkills2MyStats.h.
#include "SwgCuiSkills2MyStats.h"

#include "Callback.h"
#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiSkillManager.h"
#include "PlayerObject.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCharacterTable.h"
#include "SwgCuiCharacterUtil.h"
#include "Transceiver.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIPage.h"
#include "UITableModelDefault.h"

#include <cctype>
#include <cstring>

namespace
{
    const char *const cs_privatePrefix = "private_";
    const char *const cs_certPrefix = "cert_";

    // 0: the first eight characters equal "private_" without regard to case
    bool startsWithPrivate(const std::string &name)
    {
        for (size_t i = 0; i < 8; ++i)
        {
            const unsigned char a = i < name.size() ? static_cast<unsigned char>(name[i]) : 0;
            if (std::tolower(a) != std::tolower(static_cast<unsigned char>(cs_privatePrefix[i])))
                return false;
            if (a == 0)
                return true;
        }
        return true;
    }
}

// the receiver the mediator hangs on the preferences callback (8 bytes: vptr, back pointer)
class SwgCuiSkills2MyStats::ExpMonitorCallbackReceiver : public CallbackReceiver
{
public:
    explicit ExpMonitorCallbackReceiver(SwgCuiSkills2MyStats &owner) : m_owner(owner) {}
    virtual void performCallback() { m_owner.updateExpMonitorCheckbox(); }
    virtual ~ExpMonitorCallbackReceiver() {}

private:
    SwgCuiSkills2MyStats &m_owner;
};

SwgCuiSkills2MyStats::SwgCuiSkills2MyStats(UIPage &page)
: CuiMediator("SwgCuiSkills2MyStats", page),
  UIEventCallback(),
  m_tableMods(nullptr),
  m_tableExp(nullptr),
  m_tableCerts(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_checkExpMonitor(nullptr),
  m_receiver(nullptr)
{
    m_receiver = new ExpMonitorCallbackReceiver(*this);
    getCodeDataObject(TUITable, m_tableMods, "tableMods", false);
    getCodeDataObject(TUITable, m_tableExp, "tableExp", false);
    getCodeDataObject(TUITable, m_tableCerts, "tableCerts", false);
    getCodeDataObject(TUICheckbox, m_checkExpMonitor, "checkExpMonitor", false);
    registerMediatorObject(*m_checkExpMonitor, true);
}

SwgCuiSkills2MyStats::~SwgCuiSkills2MyStats()
{
    delete m_receiver;
    m_receiver = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiSkills2MyStats::performActivate()
{
    m_callback->connect(*this, &SwgCuiSkills2MyStats::onSkillModsChanged, static_cast<CreatureObject::Messages::SkillModsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2MyStats::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2MyStats::onCommandsChanged, static_cast<SwgCuiCharacterMessages::CommandsChanged *>(nullptr));
    updateMods();
    updateExperience();
    updateCertifications();
    m_checkExpMonitor->SetChecked(SwgCuiCharacterHost::get().getUseExpMonitor(), false);
    if (Callback *const preferences = SwgCuiCharacterHost::get().getPreferencesCallback())
        preferences->attachReceiver(*m_receiver);
}

void SwgCuiSkills2MyStats::performDeactivate()
{
    if (Callback *const preferences = SwgCuiCharacterHost::get().getPreferencesCallback())
        preferences->detachReceiver(*m_receiver);
    m_callback->disconnect(*this, &SwgCuiSkills2MyStats::onSkillModsChanged, static_cast<CreatureObject::Messages::SkillModsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2MyStats::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2MyStats::onCommandsChanged, static_cast<SwgCuiCharacterMessages::CommandsChanged *>(nullptr));
}

void SwgCuiSkills2MyStats::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkExpMonitor)
        SwgCuiCharacterHost::get().setUseExpMonitor(m_checkExpMonitor->IsChecked());
}

void SwgCuiSkills2MyStats::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkExpMonitor)
        SwgCuiCharacterHost::get().setUseExpMonitor(m_checkExpMonitor->IsChecked());
}

void SwgCuiSkills2MyStats::updateExpMonitorCheckbox()
{
    m_checkExpMonitor->SetChecked(SwgCuiCharacterHost::get().getUseExpMonitor(), false);
}

void SwgCuiSkills2MyStats::onSkillModsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
        updateMods();
}

void SwgCuiSkills2MyStats::onExperienceChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        updateExperience();
}

void SwgCuiSkills2MyStats::onCommandsChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        updateCertifications();
}

void SwgCuiSkills2MyStats::updateMods()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    if (!CuiManagersHost::get().hasPlayerCreature())
        return;
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableMods);
    if (!model)
        return;

    std::vector<SwgCuiCharacterHost::SkillMod> mods;                                // creature +0x77c, copied first
    host.getSkillMods(mods);
    for (std::vector<SwgCuiCharacterHost::SkillMod>::const_iterator i = mods.begin(); i != mods.end(); ++i)
    {
        if (startsWithPrivate(i->name))
            continue;
        const int value = i->value;                                                 // node +0x1c
        const int bonus = i->bonus;                                                 // node +0x20
        Unicode::String name;
        CuiSkillManager::localizeSkillModName(i->name, name);
        UIData *const cell = SwgCuiCharacterTable::appendCell(*model, 0, i->name.c_str(), name);
        SwgCuiCharacterTable::appendCell(*model, 1, nullptr, bonus == 0 ? SwgCuiCharacterUtil::formatInt("%+d", value) : SwgCuiCharacterUtil::formatInt("%+d/%+d", value, value + bonus));
        Unicode::String description;
        CuiSkillManager::localizeSkillModDesc(i->name, description);
        name.push_back(static_cast<Unicode::String::value_type>('\n'));
        name += description;
        if (cell)
            cell->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, name);
    }
    SwgCuiCharacterTable::end(*m_tableMods, model);
}

void SwgCuiSkills2MyStats::updateExperience()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    if (!CuiManagersHost::get().hasPlayerCreature())
        return;
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableExp);
    if (!model)
        return;

    std::vector<SwgCuiCharacterHost::Experience> experience;                        // PlayerObject +0x310
    host.getExperience(experience);
    for (std::vector<SwgCuiCharacterHost::Experience>::const_iterator i = experience.begin(); i != experience.end(); ++i)
    {
        Unicode::String name;
        CuiSkillManager::localizeExpName(i->name, name);
        UIData *const cell = SwgCuiCharacterTable::appendCell(*model, 0, i->name.c_str(), name);
        SwgCuiCharacterTable::appendCell(*model, 1, nullptr, SwgCuiCharacterUtil::formatInt("%+d", i->value));
        Unicode::String description;
        CuiSkillManager::localizeExpDescription(i->name, description);
        name.push_back(static_cast<Unicode::String::value_type>('\n'));
        name += description;
        if (cell)
            cell->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, name);
    }
    SwgCuiCharacterTable::end(*m_tableExp, model);
}

void SwgCuiSkills2MyStats::updateCertifications()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    if (!CuiManagersHost::get().hasPlayerCreature())
        return;
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableCerts);
    if (!model)
        return;

    std::vector<std::string> commands;                                              // PlayerObject +0x2a0
    host.getCommands(commands);
    const size_t prefixLength = std::strlen(cs_certPrefix);
    for (std::vector<std::string>::const_iterator i = commands.begin(); i != commands.end(); ++i)
    {
        if (std::strncmp(cs_certPrefix, i->c_str(), prefixLength) != 0)
            continue;
        Unicode::String name;
        CuiSkillManager::localizeCmdName(*i, name);
        SwgCuiCharacterTable::appendCell(*model, 0, i->c_str(), name, &name);       // tooltip: the same text
    }
    SwgCuiCharacterTable::end(*m_tableCerts, model);
}
