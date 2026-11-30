// IconScreenHost.cpp -- the production CuiIconHost of CuiIconManager.
//
// The 3D widget package (CuiWidgets3dBindings) installs a CuiIconHost that only creates the object list viewer; every other service of the icon manager stayed on
// the logging defaults of the icons package, although each original it names is reconstructed by now.  This host forwards them to those reconstructions and hands the
// viewer factory to the host it replaces (so the widget is still created).  Nothing here answers on its own.
#include "ScreenHostsInternal.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiCombatManager.h"
#include "CuiIconHost.h"
#include "CuiMenuInfoTable.h"
#include "CuiPreferences.h"
#include "CuiRadialMenuManager.h"
#include "CuiSocialsManager.h"
#include "DraftSchematicText.h"
#include "ExamineText.h"
#include "Game.h"
#include "Object.h"
#include "SpriteAppearance.h"
#include "UICursor.h"
#include "UIManager.h"
#include "UITypeID.h"

namespace
{
    bool s_installed = false;
    CuiIconHost *s_previous = nullptr;   // the host this one replaced (CuiWidgets3dBindings' viewer factory), null for the library default

    class ProductionIconHost : public CuiIconHost
    {
    public:
        const Object *getPlayerCreature() override { return Game::getPlayerCreature(); }
        bool getRotateInventoryObjects() override { return CuiPreferences::getRotateInventoryObjects(); }
        uint32_t getSocialIdForCommandName(const std::string &commandName) override
        {
            return CuiSocialsManager::getSocialIdForCommandName(commandName);
        }
        bool isCombatCommand(const std::string &commandName) override { return CuiCombatManager::isCombatCommand(commandName); }
        UICursor *findDefaultCursor(const ClientObject &object) override
        {
            return ScreenHostsInternal::findDefaultCursor(const_cast<ClientObject &>(object));
        }
        // ObjectAttributeManager::formatDescriptionIfNewer (CuiIconManager call: the icon's minimal flag +0x38 and attribute frame +0x28)
        bool formatDescriptionIfNewer(const NetworkId &id, Unicode::String &header, Unicode::String &description, Unicode::String &attributes, bool minimal,
                                      int &lastUpdate) override
        {
            return ExamineText::formatHeaderAndDesc(id, header, description, attributes, minimal, lastUpdate);
        }
        // DraftSchematicManager::formatDescriptionIfNewer (call: the same two icon fields, considerResource = 0)
        bool formatDraftSchematicDescriptionIfNewer(ClientObject &obj, Unicode::String &header, Unicode::String &description, Unicode::String &attributes, bool minimal,
                                                    int &lastUpdate) override
        {
            return DraftSchematicText::formatDescriptionIfNewer(obj, header, description, attributes, minimal, lastUpdate, nullptr);
        }
        // __RTDynamicCast(object->getAppearance, Appearance -> SpriteAppearance) != 0
        bool hasSpriteAppearance(const Object &object) override
        {
            return dynamic_cast<const SpriteAppearance *>(object.getAppearance()) != nullptr;
        }
        // new CuiWidget3dObjectListViewer: the 3D widget package's factory (the host replaced at install)
        CuiIconViewer *createObjectListViewer() override
        {
            return s_previous ? s_previous->createObjectListViewer() : CuiIconHost::createObjectListViewer();
        }
    };

    ProductionIconHost s_iconHost;
}

// CuiRadialMenuManager::findDefaultAction of the object; with an action, the menu info entry of (action, game object type)
// gives the cursor (+0x1c, the UICursor the table resolved from its path).  Shared by the HUD's hovered-object cursor (HudTargeting) and the icon viewers.
UICursor *ScreenHostsInternal::findDefaultCursor(Object &object)
{
    const int type = CuiRadialMenuManager::findDefaultAction(object);
    if (type == 0)
        return nullptr;
    const ClientObject *const clientObject = object.asClientObject();
    const unsigned int got = clientObject ? static_cast<unsigned int>(clientObject->getGameObjectType()) : 0u;
    const char *const path = Cui::MenuInfoTypes::getCursorPath(type, got);
    return path ? static_cast<UICursor *>(UIManager::gUIManager().GetObjectFromPath(path, TUICursor)) : nullptr;
}

void ScreenHostsInternal::installIconHost()
{
    if (s_installed)
        return;
    CuiIconHost &current = CuiIconHost::get();
    s_previous = &current == &s_iconHost ? nullptr : &current;
    CuiIconHost::setHost(&s_iconHost);
    s_installed = true;
}

void ScreenHostsInternal::removeIconHost()
{
    if (!s_installed)
        return;
    if (&CuiIconHost::get() == &s_iconHost)
        CuiIconHost::setHost(s_previous);   // back to the 3D widget package's host (or the library default)
    s_previous = nullptr;
    s_installed = false;
}

bool ScreenHostsInternal::isIconHostInstalled() { return s_installed && &CuiIconHost::get() == &s_iconHost; }
