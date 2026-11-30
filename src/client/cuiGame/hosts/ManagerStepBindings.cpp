// ManagerStepBindings.cpp -- plugs the reconstructed UI managers into their places in CuiManagerManager::install / remove / update, so that the
// screens' production hosts have live managers behind them: the chat (CuiChatManager, CuiSpatialChatManager, CuiSystemMessageManager, CuiSocialsManager, CuiChatBubbleManager),
// the world overlays (CuiObjectTextManager, CuiDamageManager), the inventory (CuiInventoryManager, CuiIconManager, CuiRadialMenuManager), the character (CuiSkillManager,
// BadgeManager, CuiModifierManager), the mail (CuiPersistentMessageManager), the missions (CuiMissionManager), the points of interest (CuiPoiManager), the server driven pages
// (CuiDataDrivenPageManager), the conversation (CuiConversationManager) and the combat manager (CuiCombatManager::install / remove).
// The steps other libraries own stay as they are (the login managers, the instant messages, the customer service and knowledge base, the crafting / resource / survey
// managers, the keymap, the message queue, the chat rooms and the auction manager; CuiSettings / CuiPreferences are installed by the start-up code of
// package).  Steps whose manager is not reconstructed (CuiActionManager, CuiTextManager, CuiWorkspace, ...) keep logging.
#include "BadgeManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiChatManager.h"
#include "CuiCombatActions.h"
#include "CuiConversationManager.h"
#include "CuiDamageManager.h"
#include "CuiDataDrivenPageManager.h"
#include "CuiIconManager.h"
#include "CuiInventoryManager.h"
#include "CuiManagerManager.h"
#include "CuiMissionManager.h"
#include "CuiModifierManager.h"
#include "CuiObjectTextManager.h"
#include "CuiPersistentMessageManager.h"
#include "CuiPoiManager.h"
#include "CuiTextManager.h"
#include "CuiRadialMenuManager.h"
#include "CuiSkillManager.h"
#include "CuiSocialsManager.h"
#include "CuiSpatialChatManager.h"
#include "CuiSystemMessageManager.h"
#include "ScreenHostsInternal.h"

#include <set>
#include <utility>

namespace
{
    typedef CuiManagerManager::StepArgs Args;

    int s_bound = 0;
    int s_rejected = 0;                                      // steps CuiManagerManager does not know (a wrong address)
    std::set<std::pair<int, unsigned int> > s_boundSteps;    // (phase, address) of every step bound

    void bind(CuiManagerManager::Phase phase, unsigned int address, const CuiManagerManager::Handler &handler)
    {
        if (CuiManagerManager::setHandler(phase, address, handler))
        {
            ++s_bound;
            s_boundSteps.insert(std::make_pair(static_cast<int>(phase), address));
        }
        else
            ++s_rejected;
    }
    void install(unsigned int address, void (*function)()) { bind(CuiManagerManager::Install, address, [function](const Args &) { function(); }); }
    void remove(unsigned int address, void (*function)()) { bind(CuiManagerManager::Remove, address, [function](const Args &) { function(); }); }
    void update(unsigned int address, void (*function)()) { bind(CuiManagerManager::Update, address, [function](const Args &) { function(); }); }
    void updateDelta(unsigned int address, void (*function)(float)) { bind(CuiManagerManager::Update, address, [function](const Args &a) { function(a.elapsedTime); }); }

    void installBadges() { BadgeManager::install(); }
    void installDataDrivenPages() { CuiDataDrivenPageManager::install(); }
    void removeDataDrivenPages() { CuiDataDrivenPageManager::remove(); }
}

int ScreenHostsInternal::getBoundManagerStepCount() { return s_bound; }
int ScreenHostsInternal::getRejectedManagerStepCount() { return s_rejected; }
bool ScreenHostsInternal::isManagerStepBound(int phase, unsigned int address) { return s_boundSteps.count(std::make_pair(phase, address)) != 0; }

void ScreenHostsInternal::bindManagerSteps()
{
    s_bound = 0;
    s_rejected = 0;
    s_boundSteps.clear();
    // chat: CuiSpatialChatManager, CuiChatManager, CuiSystemMessageManager, CuiSocialsManager
    install(0x91b6c0, &CuiSpatialChatManager::install);     remove(0x91b920, &CuiSpatialChatManager::remove);
    install(0x9e8ab0, &CuiChatManager::install);            remove(0x9e8c50, &CuiChatManager::remove);
    install(0x8abd20, &CuiSystemMessageManager::install);   remove(0x8abe80, &CuiSystemMessageManager::remove);
    install(0x9704b0, &CuiSocialsManager::install);         remove(0x9706b0, &CuiSocialsManager::remove);
    // the chat bubbles take the root page
    bind(CuiManagerManager::Install, 0x9530f0, [](const Args &a) { if (a.rootPage) CuiChatBubbleManager::install(*a.rootPage); });
    remove(0x953940, &CuiChatBubbleManager::remove);

    // the world overlays: CuiObjectTextManager / update, CuiDamageManager
    install(0x8a58b0, []() { CuiObjectTextManager::install(); });
    remove(0x8a5c80, &CuiObjectTextManager::remove);
    update(0x8a8a00, &CuiObjectTextManager::update);
    install(0x9566c0, &CuiDamageManager::install);          remove(0x956850, &CuiDamageManager::remove);
    install(0x8a0bf0, &CuiTextManager::install);            remove(0x8a0e50, &CuiTextManager::remove);        // the screen space text (names, fly text, damage numbers)

    // the inventory: CuiInventoryManager / update, CuiIconManager / update, CuiRadialMenuManager / update
    install(0x8d8c60, &CuiInventoryManager::install);       remove(0x8d9020, &CuiInventoryManager::remove);   updateDelta(0x8d9170, &CuiInventoryManager::update);
    install(0x9d4000, &CuiIconManager::install);            remove(0x9d4fc0, &CuiIconManager::remove);        updateDelta(0x9d6620, &CuiIconManager::update);
    install(0x969680, &CuiRadialMenuManager::install);      remove(0x969820, &CuiRadialMenuManager::remove);  update(0x9698c0, &CuiRadialMenuManager::update);

    // the character: CuiSkillManager, BadgeManager, CuiModifierManager / update
    install(0x8afd90, &CuiSkillManager::install);           remove(0x8b0070, &CuiSkillManager::remove);
    install(0xa12880, &installBadges);                      remove(0xa12b90, []() { BadgeManager::remove(); });
    install(0x9430b0, &CuiModifierManager::install);        remove(0x9431a0, &CuiModifierManager::remove);    updateDelta(0x943300, &CuiModifierManager::update);

    // mail, missions, points of interest, server driven pages, conversations
    install(0x8efd90, &CuiPersistentMessageManager::install);   remove(0x8f0380, &CuiPersistentMessageManager::remove);   updateDelta(0x8f3400, &CuiPersistentMessageManager::update);
    install(0x978350, &CuiMissionManager::install);         remove(0x9785f0, &CuiMissionManager::remove);     updateDelta(0x97b560, &CuiMissionManager::update);
    install(0xa0f380, &CuiPoiManager::install);             remove(0xa0f3a0, &CuiPoiManager::remove);
    install(0xa45cc0, &installDataDrivenPages);             remove(0xa463b0, &removeDataDrivenPages);
    install(0x8e70d0, &CuiConversationManager::install);    remove(0x8e71b0, &CuiConversationManager::remove);

    // the combat manager: its twelve target cycling CuiActions go to the CuiActionManager (installed before it, step), the three creature callbacks, the damage
    // over head options
    install(0x8c74a0, &CuiCombatActions::install);          remove(0x8c7c30, &CuiCombatActions::remove);
}
