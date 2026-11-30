// ExamineScreenHost.cpp -- the production ExamineHost::Host: the examine window (SwgCuiExamine) and the item info panel (SwgCuiInventoryInfo) of the inventory, trade and crafting
// screens.  The profanity filter and the text filter, the player biography / badge requests, the game object type name and the "unknown object" label are live; the guild
// request and the badge descriptions are the real defaults of the library.
// DraftSchematicManager::formatDescriptionIfNewer goes to the builder (DraftSchematicText); the debug text of an object that
// is no ClientObject is ObjectAttributeManager::formatDebugInfo.
#include "ExamineHost.h"

#include "ClientObject.h"
#include "DatapadExternals.h"
#include "DraftSchematicText.h"
#include "Game.h"
#include "GameObjectTypeNames.h"
#include "ObjectAttributeManager.h"
#include "PlayerObject.h"
#include "ResourceTypeManager.h"
#include "ScreenHostsInternal.h"
#include "TextManager.h"

namespace
{
    class ProductionExamineHost : public ExamineHost::Host
    {
    public:
        bool isProfanityFiltered() override { return ScreenHostsInternal::isProfanityFiltered(); }
        Unicode::String filterText(const Unicode::String &text) override { return TextManager::filterText(text); }
        void requestBiography(PlayerObject &player) override { ScreenHostsInternal::requestBiography(player); }
        void requestBadges(PlayerObject &player) override { ScreenHostsInternal::requestBadges(player); }
        Unicode::String getBiography(const PlayerObject &player) override { return player.getBiography(); }
        Unicode::String getGameObjectTypeName(const ClientObject &object) override
        {
            return GameObjectTypeNames::getLocalizedName(object.getGameObjectType());
        }
        bool formatUnloadedObject(const NetworkId &id, Unicode::String &header) override
        {
            return ResourceTypeManager::createTypeDisplayLabel(id, header);
        }
        // as SwgCuiInventoryInfo::setInfoObject calls it: minimal = 0, the caller's frame, considerResource = 0
        bool formatDraftSchematic(ClientObject &object, Unicode::String &name, Unicode::String &desc, Unicode::String &attribs, int &frame) override
        {
            return DraftSchematicText::formatDescriptionIfNewer(object, name, desc, attribs, false, frame, nullptr);
        }
        // as SwgCuiInventoryInfo and SwgCuiExamine call it for an examined object that is no ClientObject
        void formatDebugInfo(Object &object, Unicode::String &out) override { ObjectAttributeManager::formatDebugInfo(object, out); }
    };

    ProductionExamineHost s_examineHost;
}

void ScreenHostsInternal::installExamineHost()
{
    ExamineHost::setHost(&s_examineHost);
    // ObjectAttributeManager::formatDebugInfo prints GameObjectTypes::getCanonicalName of the examined object
    DatapadExternals::hooks().getGameObjectTypeCanonicalName = [](int type) { return GameObjectTypeNames::getName(type); };
}
void ScreenHostsInternal::removeExamineHost() { ExamineHost::setHost(nullptr); }
bool ScreenHostsInternal::isExamineHostInstalled() { return &ExamineHost::host() == &s_examineHost; }
