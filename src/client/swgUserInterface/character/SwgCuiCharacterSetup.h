// SwgCuiCharacterSetup.h -- the mediator factory registrations of the character screens, in the order SwgCuiMediatorFactorySetup::install makes them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSETUP_H

namespace SwgCuiCharacterSetup
{
    struct MediatorNames
    {
        static const char *const DeleteSkillConfirmation;
        static const char *const ExpMonitorBox;
        static const char *const Skills2;
    };

    // adds the three constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Also calls
    // installSkillManagerReceivers.
    void installMediators();

    // connects CuiSkillManager's ExperienceChanged and DeleteSkillConfirmation receivers, once per process
    void installSkillManagerReceivers();
}

#endif
