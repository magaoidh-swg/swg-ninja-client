// CraftingHost.cpp -- see CraftingHost.h.
#include "CraftingHost.h"

#include "ObjectTemplate.h"

#include <cstdio>
#include <set>

namespace
{
    CraftingHost *s_host = nullptr;

    std::set<std::string> &reports()
    {
        static std::set<std::string> *const logged = new std::set<std::string>;
        return *logged;
    }
}

void CraftingHost::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (reports().insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void CraftingHost::setHost(CraftingHost *host) { s_host = host; }

CraftingHost &CraftingHost::get()
{
    static CraftingHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

void CraftingHost::resetUnimplementedReports() { reports().clear(); }
bool CraftingHost::wasReported(const char *what) { return reports().count(std::string(what ? what : "")) != 0; }

// Game::getSinglePlayer is false in a client that talks to a server
bool CraftingHost::isSinglePlayer() { return false; }

int CraftingHost::findCurrentStage()
{
    unimplemented("CraftingHost::findCurrentStage (CuiCraftManager)");
    return 0;
}

ClientObject *CraftingHost::getCraftingTool()
{
    unimplemented("CraftingHost::getCraftingTool (CuiCraftManager)");
    return nullptr;
}

ClientObject *CraftingHost::getCraftingStationHopperInput()
{
    unimplemented("CraftingHost::getCraftingStationHopperInput (CuiCraftManager)");
    return nullptr;
}

ManufactureSchematicObject *CraftingHost::getManufactureSchematic()
{
    unimplemented("CraftingHost::getManufactureSchematic (CuiCraftManager)");
    return nullptr;
}

ClientObject *CraftingHost::getSchematicPrototype()
{
    unimplemented("CraftingHost::getSchematicPrototype (CuiCraftManager)");
    return nullptr;
}

const std::vector<DraftSlot> &CraftingHost::getSlots()
{
    static const std::vector<DraftSlot> empty;
    unimplemented("CraftingHost::getSlots (CuiCraftManager)");
    return empty;
}

const std::pair<uint32_t, uint32_t> &CraftingHost::getCurrentDraftSchematicCrc()
{
    static const std::pair<uint32_t, uint32_t> none(0, 0);
    unimplemented("CraftingHost::getCurrentDraftSchematicCrc (CuiCraftManager)");
    return none;
}

const std::vector<CraftDraftEntry> &CraftingHost::getSchematics()
{
    static const std::vector<CraftDraftEntry> empty;
    unimplemented("CraftingHost::getSchematics (CuiCraftManager)");
    return empty;
}

int CraftingHost::getSlotTransferStatus(int)
{
    unimplemented("CraftingHost::getSlotTransferStatus (CuiCraftManager)");
    return 0;
}

// the slot vector element, null for a negative index or an index past the end
const DraftSlot *CraftingHost::getSlot(int index)
{
    const std::vector<DraftSlot> &slots = getSlots();
    if (index < 0 || index >= static_cast<int>(slots.size()))
        return nullptr;
    return &slots[static_cast<size_t>(index)];
}

void CraftingHost::startCrafting(const NetworkId &)
{
    unimplemented("CraftingHost::startCrafting (CuiCraftManager)");
}

void CraftingHost::stopCrafting(bool, bool)
{
    unimplemented("CraftingHost::stopCrafting (CuiCraftManager)");
}

void CraftingHost::requestDraftSlots(int)
{
    unimplemented("CraftingHost::requestDraftSlots (CuiCraftManager)");
}

void CraftingHost::transferToSlot(const NetworkId &, int, int)
{
    unimplemented("CraftingHost::transferToSlot (CuiCraftManager)");
}

void CraftingHost::removeFromSlot(int, const NetworkId &)
{
    unimplemented("CraftingHost::removeFromSlot (CuiCraftManager)");
}

void CraftingHost::assemble(bool)
{
    unimplemented("CraftingHost::assemble (CuiCraftManager)");
}

void CraftingHost::createMessageBox(const Unicode::String &)
{
    unimplemented("CraftingHost::createMessageBox (CuiMessageBox::createMessageBox)");
}

CuiMediator *CraftingHost::createInfoMediator(UIPage &, bool)
{
    unimplemented("CraftingHost::createInfoMediator (SwgCuiInventoryInfo)");
    return nullptr;
}

void CraftingHost::infoSetObject(CuiMediator &, ClientObject *, bool)
{
    unimplemented("CraftingHost::infoSetObject (SwgCuiInventoryInfo)");
}

void CraftingHost::infoConnectSelection(CuiMediator &, CuiContainerSelectionChanged::TransceiverType &)
{
    unimplemented("CraftingHost::infoConnectSelection (SwgCuiInventoryInfo)");
}

void CraftingHost::infoDisconnectSelection(CuiMediator &, CuiContainerSelectionChanged::TransceiverType &)
{
    unimplemented("CraftingHost::infoDisconnectSelection (SwgCuiInventoryInfo)");
}

float CraftingHost::calculateResourceMatch(const DraftSchematicInfo &, const NetworkId &)
{
    unimplemented("CraftingHost::calculateResourceMatch (DraftSchematicInfo)");
    return 0.0f;
}

bool CraftingHost::formatDraftDescription(const ClientObject &, Unicode::String &, Unicode::String &, Unicode::String &, ClientObject *)
{
    unimplemented("CraftingHost::formatDraftDescription (DraftSchematicManager::formatDescriptionIfNewer)");
    return false;
}

NetworkId CraftingHost::findResourceTypeByName(const Unicode::String &)
{
    unimplemented("CraftingHost::findResourceTypeByName (ResourceTypeManager::findTypeByName)");
    return NetworkId::cms_invalid;
}

void CraftingHost::createSlotDescription(const DraftSlot &, const ManufactureSchematicObject &, Unicode::String &, Unicode::String &, Unicode::String &)
{
    unimplemented("CraftingHost::createSlotDescription (DraftSchematicInfo)");
}

bool CraftingHost::createOptionDescription(const DraftSlot &, const ManufactureSchematicObject *, int, Unicode::String &)
{
    unimplemented("CraftingHost::createOptionDescription (DraftSchematicInfo)");
    return false;
}

Unicode::String CraftingHost::getGameObjectTypeLocalizedName(int)
{
    unimplemented("CraftingHost::getGameObjectTypeLocalizedName (GameObjectTypes::getLocalizedName)");
    return Unicode::String();
}

Object *CraftingHost::createObject(const char *templateName)
{
    return ObjectTemplate::createObject(templateName);
}
