// CuiMediatorHost.h -- the seams between CuiMediator / CuiMediatorFactory / CuiManager and the libraries that own the classes they call into.
//
// CuiWorkspaceHost -- the part of CuiWorkspace the mediators use.  The original method each virtual stands for is noted next to it; the workspace package
// CuiMediatorHost::Services -- plain callbacks for everything else.
#ifndef SWG_CLIENT_USERINTERFACE_CUIMEDIATORHOST_H
#define SWG_CLIENT_USERINTERFACE_CUIMEDIATORHOST_H

#include "UITypes.h"

#include <functional>
#include <set>
#include <string>
#include <typeinfo>

class CuiMediator;
class Object;
class UIBaseObject;
class UIPage;
class UIWidget;

class CuiWorkspaceHost
{
public:
    virtual ~CuiWorkspaceHost() {}
    virtual bool getEnabled() const = 0;                          // byte at CuiWorkspace +0x14 (tested by CuiMediator::activate)
    virtual void updateGlow() = 0;
    virtual bool hasMediator(const CuiMediator &mediator) const = 0;
    virtual void addMediator(CuiMediator &mediator) = 0;
    virtual void focusMediator(CuiMediator &mediator, bool focus) = 0;
    virtual void close(CuiMediator &mediator) = 0;
    virtual void iconify(CuiMediator &mediator) = 0;
    virtual void maximize(CuiMediator &mediator) = 0;
    virtual void restore(CuiMediator &mediator) = 0;
    virtual UIPage &getPage() = 0;                                        // the page the workspace keeps its mediators in (CuiWorkspace +0x18)
    virtual CuiMediator *findMediatorByType(const std::type_info &type) = 0;
    // places `rect` (a mediator's saved size / location) inside the workspace and applies it to `page`
    virtual void autoPositionMovingRect(UIWidget &page, const UIRect &rect, bool apply) = 0;
};

namespace CuiMediatorHost
{
    struct Services
    {
        // ---- game ----------------------------------------------------------------------------------------------------------------------------------
        std::function<CuiWorkspaceHost *()> getGameWorkspace;                    // CuiWorkspace::getGameWorkspace
        std::function<float()> getElapsedTime;                                   // Game::getElapsedTime
        std::function<Object *()> getPlayer;                                     // Game::getPlayer
        std::function<const Object *(const Object &)> getFirstParentInWorld;
        // message the player gets when an associated object is lost / out of range: CuiStringIds sui_obj_lost (object == nullptr) or
        // sui_out_of_range_prose with the object name, through CuiSystemMessageManager::sendFakeSystemMessage
        std::function<void(Object *object)> reportObjectOutOfRange;

        // ---- CuiPreferences / CuiSettings ----------------------------------------------------------------------------------------------------------------
        std::function<bool()> getShowPopupHelp;
        std::function<void(const std::string &owner)> settingsClearDataForOwner;
        std::function<void(const std::string &owner, const char *name, bool value)> settingsSaveBoolean;
        std::function<void(const std::string &owner, const char *name, bool &value)> settingsLoadBoolean;
        std::function<void(const std::string &owner, const UISize &size)> settingsSaveSize;
        std::function<void(const std::string &owner, const UIPoint &location)> settingsSaveLocation;
        std::function<void(const std::string &owner, UISize &size)> settingsLoadSize;
        std::function<void(const std::string &owner, UIPoint &location)> settingsLoadLocation;
        std::function<void(bool dirty)> settingsSetDirty;

        // ---- CuiPopupHelp (the popup help mediator is created through CuiMediatorFactory under CuiMediatorTypes::PopupHelp) ----------------------------------
        std::function<void(CuiMediator &popup, CuiMediator &owner, UIBaseObject &data)> popupHelpSetData;
        std::function<void(CuiMediator &popup)> popupHelpAutoPosition;
        std::function<void(CuiMediator &popup, bool force)> popupHelpSetForceClose;
        // UICheckbox::SetChecked -- the checkbox widget belongs to the widget packages
        std::function<void(UIWidget &checkbox, bool checked, bool callback)> checkboxSetChecked;

        // UI manager popup menus (UIManager FindAssociatedPopupMenu / PopContextWidgets)
        std::function<void(UIPage &page)> popContextWidgetsFor;
        // UITextbox select-all + move the caret to the end of the line for a focused text box
        std::function<void(UIWidget &textbox)> textboxSelectAllAtEnd;

    };

    Services &services();                                    // process-wide; filled in by the application / tests
    void reset();                                            // all hooks off, UNIMPLEMENTED log cleared
    // Logs "UNIMPLEMENTED: <what>" once per distinct text (to stderr) and keeps the set for tests.
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

#endif
