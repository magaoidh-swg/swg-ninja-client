// CraftingScreenHost.cpp -- the production CraftingHost (draft / assembly pages) and CraftResultHost::Host (experiment / customize / option / summary pages).  Both build on the
// hosts that already forward the session state and the requests to CuiCraftManager; this adds what those left on the defaults: the single player flag (Game, instead of
// the CuiManagersHost the application might not have), the pages' info mediator (SwgCuiInventoryInfo), the message box, the game object type names and the object factory.
// binds the rest of the CraftingHost seams: DraftSchematicInfo's text / rating builders (DraftSchematicText.cpp) and DraftSchematicManager
// formatDescriptionIfNewer, the experiment / summary tooltip seam of CraftResultHost, and installs the server message bindings of the session (CraftSessionBindings.cpp).  Still logged by the defaults: the UITreeView of the
// draft page.
#include "CraftResultManagerHost.h"
#include "CraftSessionBindings.h"
#include "DraftSchematicText.h"
#include "ManufactureSchematicObject.h"
#include "ResourceContainerObject.h"
#include "CraftingManagerHost.h"

#include "ClientObject.h"
#include "CuiMessageBox.h"
#include "Game.h"
#include "GameObjectTypeNames.h"
#include "ObjectTemplate.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiInventoryInfo.h"
#include "UIPage.h"

namespace
{
    class ProductionCraftingHost : public CraftingManagerHost
    {
    public:
        bool isSinglePlayer() override { return Game::getSinglePlayer(); }
        void createMessageBox(const Unicode::String &text) override { CuiMessageBox::createMessageBox(text, nullptr, true, false); }   // text, 0, true, false
        CuiMediator *createInfoMediator(UIPage &page, bool flag) override { return new SwgCuiInventoryInfo(page, flag); }
        void infoSetObject(CuiMediator &info, ClientObject *object, bool flag) override
        {
            if (SwgCuiInventoryInfo *const i = dynamic_cast<SwgCuiInventoryInfo *>(&info))
                i->setObject(object, flag);
        }
        void infoConnectSelection(CuiMediator &info, CuiContainerSelectionChanged::TransceiverType &transceiver) override
        {
            if (SwgCuiInventoryInfo *const i = dynamic_cast<SwgCuiInventoryInfo *>(&info))
                i->connectToSelection(transceiver);
        }
        void infoDisconnectSelection(CuiMediator &info, CuiContainerSelectionChanged::TransceiverType &transceiver) override
        {
            if (SwgCuiInventoryInfo *const i = dynamic_cast<SwgCuiInventoryInfo *>(&info))
                i->disconnectFromSelection(transceiver);
        }
        Unicode::String getGameObjectTypeLocalizedName(int gameObjectType) override { return GameObjectTypeNames::getLocalizedName(gameObjectType); }
        Object *createObject(const char *templateName) override { return ObjectTemplate::createObject(templateName); }

        float calculateResourceMatch(const DraftSchematicInfo &info, const NetworkId &resourceType) override
        {
            return DraftSchematicText::calculateResourceMatch(info, resourceType);
        }
        // as the assembly page calls it: minimal = false, a frame variable that starts at 0 (every call rebuilds), the selected resource container
        bool formatDraftDescription(const ClientObject &draftObject, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs,
                                    ClientObject *resourceObject) override
        {
            int frame = 0;
            return DraftSchematicText::formatDescriptionIfNewer(draftObject, header, desc, attribs, false, frame, dynamic_cast<ResourceContainerObject *>(resourceObject));
        }
        void createSlotDescription(const DraftSlot &slot, const ManufactureSchematicObject &manufactureSchematic, Unicode::String &one, Unicode::String &two,
                                   Unicode::String &three) override
        {
            DraftSchematicText::createSlotDescription(slot, &manufactureSchematic, one, two, three);
        }
        bool createOptionDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, int optionIndex, Unicode::String &desc) override
        {
            return DraftSchematicText::createOptionDescription(slot, manufactureSchematic, optionIndex, desc, true, true);
        }
    };

    class ProductionCraftResultHost : public CraftResultManagerHost::Host
    {
    public:
        bool getSinglePlayer() override { return Game::getSinglePlayer(); }
        // the experiment attribute / craft summary tooltips:(info, out, attribName, showWeights = false, considerResource = 0) as call it
        void formatDraftAttribWeights(const DraftSchematicInfo &info, Unicode::String &out, const Unicode::String &attribName) override
        {
            DraftSchematicText::formatDraftAttribWeights(info, out, attribName, false, nullptr);
        }
    };

    ProductionCraftingHost s_craftingHost;
    ProductionCraftResultHost s_craftResultHost;
}

void ScreenHostsInternal::installCraftingHosts()
{
    CraftingHost::setHost(&s_craftingHost);
    CraftResultHost::setHost(&s_craftResultHost);
    CraftSessionBindings::install();                // ClientController::handleMessage cases 0x102 .. 0x1c2 -> CuiCraftManager, the two page notifications
}

void ScreenHostsInternal::removeCraftingHosts()
{
    CraftSessionBindings::remove();
    CraftingHost::setHost(nullptr);
    CraftResultHost::setHost(nullptr);
}

bool ScreenHostsInternal::isCraftingHostsInstalled() { return &CraftingHost::get() == &s_craftingHost && &CraftResultHost::host() == &s_craftResultHost; }
