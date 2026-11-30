// ConfigClientAnimation.cpp -- see ConfigClientAnimation.h.
#include "ConfigClientAnimation.h"

#include "ConfigFile.h"

namespace
{
    bool s_disableCombatTrumping = false;
    bool s_logPriorityHandling = false;
}

void ConfigClientAnimation::install(const ConfigFile *config)
{
    s_logPriorityHandling = config ? config->getKeyBool("ClientAnimation", "logPriorityHandling", 0, false) : false;
    s_disableCombatTrumping = config ? config->getKeyBool("ClientAnimation", "disableCombatTrumping", 0, false) : false;
}

bool ConfigClientAnimation::getLogPriorityHandling() { return s_logPriorityHandling; }
bool ConfigClientAnimation::getDisableCombatTrumping() { return s_disableCombatTrumping; }
void ConfigClientAnimation::setLogPriorityHandling(bool enable) { s_logPriorityHandling = enable; }
void ConfigClientAnimation::setDisableCombatTrumping(bool enable) { s_disableCombatTrumping = enable; }
