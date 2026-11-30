// ShipObjectDestruction.cpp -- see ShipObjectDestruction.h: the install part (the five debug flags).
#include "ShipObjectDestruction.h"

#include "DebugFlags.h"
#include "ExitChain.h"

namespace
{
    bool s_installed = false;
    bool s_showSplitExplosion = true;
    bool s_playAmbientLoop = true;
    bool s_playSequenceExplosion = true;
    bool s_showDebugExplosionLines = false;
    bool s_randomizePlanes = false;
    const char *const cs_section = "ClientGame/ShipObjectDestruction";
}

void ShipObjectDestruction::install()
{
    s_installed = true;
    DebugFlags::registerFlag(s_showSplitExplosion, cs_section, "destructShowSplitExplosion");
    DebugFlags::registerFlag(s_showDebugExplosionLines, cs_section, "destructShowDebugExplosionLines");
    DebugFlags::registerFlag(s_randomizePlanes, cs_section, "destructRandomizePlanes");
    DebugFlags::registerFlag(s_playAmbientLoop, cs_section, "destructPlayAmbientLoop");
    DebugFlags::registerFlag(s_playSequenceExplosion, cs_section, "destructPlaySequenceExplosion");
    ExitChain::add(&ShipObjectDestruction::remove, "ShipObjectDestruction::remove");
}

void ShipObjectDestruction::remove()
{
    s_installed = false;
    DebugFlags::unregisterFlag(s_showSplitExplosion);
    DebugFlags::unregisterFlag(s_showDebugExplosionLines);
    DebugFlags::unregisterFlag(s_randomizePlanes);
    DebugFlags::unregisterFlag(s_playAmbientLoop);
    DebugFlags::unregisterFlag(s_playSequenceExplosion);
}

bool ShipObjectDestruction::getShowSplitExplosion() { return s_showSplitExplosion; }
bool ShipObjectDestruction::getPlayAmbientLoop() { return s_playAmbientLoop; }
bool ShipObjectDestruction::getPlaySequenceExplosion() { return s_playSequenceExplosion; }
bool ShipObjectDestruction::getShowDebugExplosionLines() { return s_showDebugExplosionLines; }
bool ShipObjectDestruction::getRandomizePlanes() { return s_randomizePlanes; }
void ShipObjectDestruction::setRandomizePlanes(bool b) { s_randomizePlanes = b; }
void ShipObjectDestruction::setPlaySequenceExplosion(bool b) { s_playSequenceExplosion = b; }
void ShipObjectDestruction::setShowSplitExplosion(bool b) { s_showSplitExplosion = b; }
