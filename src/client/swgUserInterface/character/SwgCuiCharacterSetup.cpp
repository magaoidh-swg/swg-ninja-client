// SwgCuiCharacterSetup.cpp -- see SwgCuiCharacterSetup.h.
#include "SwgCuiCharacterSetup.h"

#include "Callback.h"
#include "CuiDeleteSkillConfirmation.h"
#include "CuiMediatorFactory.h"
#include "CuiSkillManager.h"
#include "PlayerObject.h"
#include "SwgCuiExpMonitorBox.h"
#include "SwgCuiSkills2.h"
#include "SwgCuiStatMigration.h"
#include "SwgCuiCharacterMessages.h"
#include "Transceiver.h"

#include <string>

const char *const SwgCuiCharacterSetup::MediatorNames::DeleteSkillConfirmation = "DeleteSkillConfirmation";
const char *const SwgCuiCharacterSetup::MediatorNames::ExpMonitorBox = "WS_ExpMonitorBox";
const char *const SwgCuiCharacterSetup::MediatorNames::Skills2 = "WS_Skills2";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }

    // CuiSkillManager::install connects four receivers to its MessageDispatch::Callback: CreatureObject SkillsChanged and PlayerSetup
    // PlayerObject ExperienceChanged and CuiDeleteSkillConfirmation::Message::DeleteSkillConfirmation.  The last two messages are declared in
    // this library, above the managers library, so CuiSkillManager connects the first two itself and these two are connected here, for the life of the process.
    // Without them the "type yes" surrender box does nothing and gaining experience never runs the skill notification check.
    class SkillManagerReceivers : public MessageDispatch::Callback
    {
    public:
        SkillManagerReceivers()
        {
            connect(*this, &SkillManagerReceivers::experienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
            connect(*this, &SkillManagerReceivers::deleteSkillConfirmed, static_cast<CuiDeleteSkillConfirmation::Message::DeleteSkillConfirmation *>(nullptr));
        }
        void experienceChanged(const PlayerObject &player)
        {
            if (CuiSkillManager::isInstalled())
                CuiSkillManager::onExperienceChanged(player);
        }
        void deleteSkillConfirmed(const std::string &skillName)
        {
            if (CuiSkillManager::isInstalled())
                CuiSkillManager::onDeleteSkillConfirmation(skillName);
        }
    };
}

void SwgCuiCharacterSetup::installSkillManagerReceivers()
{
    static SkillManagerReceivers *const s_receivers = new SkillManagerReceivers;
    (void)s_receivers;
}

void SwgCuiCharacterSetup::installMediators()
{
    installSkillManagerReceivers();
    add<CuiDeleteSkillConfirmation>(MediatorNames::DeleteSkillConfirmation, "/confirm", false);
    add<SwgCuiExpMonitorBox>(MediatorNames::ExpMonitorBox, "/pda.expMon", true);
    add<SwgCuiSkills2>(MediatorNames::Skills2, "/Skill.skills", true);
    add<SwgCuiStatMigration>(SwgCuiStatMigration::MediatorName, SwgCuiStatMigration::PagePath, true);   // the registration "WS_StatMigration"
    // the character sheet's stat migration button (ShowStatMigration): the HUD window manager's callback (bound in GroundHudToolbar.cpp) opens the window
}
