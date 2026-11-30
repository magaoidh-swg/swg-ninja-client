// CuiCombatBindings.h -- the production bindings of the combat feedback code: the services of CuiCombatManager, the fly text
// renderer and the reticle over the real game classes, the combat seams of the HUD screens (CombatHud::Services getIntendedTargetAndCombat /
// enqueuePeaceCommand / createReticle, SwgCuiGroundRadarHost::Services::getConColor), and the text hosts the combat spam needs (CuiStringGrammarManager::Host,
// CuiStringVariablesManager::Host, ProsePackageManagerClient::Host).
//
// Handles: every ObjectHandle of CuiCombatManager and SwgCuiReticle is a `const Object *` (the base class, so a pointer into a CreatureObject converts without
// adjustment).  What these bindings do not provide (the creature species string, GameObjectTypes::getLocalizedName and the single player branch of
// TangibleObject's intended target setter) logs an UNIMPLEMENTED line once; the hide list is CuiChatBubbleManager::objectHasChatBubblesVisible.
#ifndef SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATBINDINGS_H
#define SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATBINDINGS_H

namespace CuiCombatBindings
{
    // CuiCombatManager::services() over Game / NetworkIdManager / CreatureObject / ClientCommandQueue / CommandTable
    void installManagerServices();
    // CuiStringGrammarManager::setHost + CuiStringVariablesManager::setHost + ProsePackageManagerClient::setHost (the prose expansion of system / chat messages)
    void installTextHosts();
    // ProsePackageManagerClient::setHost(nullptr) when this binding's host is the installed one (client shutdown)
    void removeTextHosts();
    // SwgCuiReticle::services()
    void installReticleServices();
    // CombatHud::services(): getIntendedTargetAndCombat, enqueuePeaceCommand, createReticle (every other entry is left as it is)
    void installCombatHud();
    // SwgCuiGroundRadarHost::services().getConColor
    void installRadar();
    // DatapadExternals::hooks.getConMessage (CuiCombatManager::getConText, the consider line of the examine attribute list)
    void installExamineAttributes();
    // FlyTextRenderer::install()
    void installFlyText();
    // CommandCppFuncs: the client function of the "attack" command (handled by CuiCombatManager)
    void installCommandFunctions();
    // all of the above
    void install();
}

#endif
