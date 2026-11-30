// CuiManager.h -- installs the UI into the client: the UI library, the CuiLayer bridge, the root page and the per-frame update / render.
//
// install order, as far as it is implemented:
//   locale -> UIManager (singleton, holds the locale string) -> CuiLayer::install -> EngineCanvas -> DrawCursor off ->
//   canvas factory (TextureCanvasFactory) -> loader -> LoadRootPage -> UITextStyleManager::LoadFonts ->
//   root->Link -> StringFactory (AddStringFactory) -> root size = render target size -> ForcePackChildren ->
//   UIManager::SetRootPage.
// After SetRootPage the original runs CuiManagerManager::install (CuiManagerManager.h), the "Strings" step (root->ResetLocalizedStrings), creates
// and opens the CuiIoWin (opt-in through InstallData::createIoWin) and calls the application's install function.  The sound canvas is
// created right after DrawCursor off.
// The client loader tokens (CuiWidget3dObjectViewer, CuiWidget3dPaperdoll, CuiWidgetGroundRadar, CuiWidget3dObjectListViewer, CuiGenericRenderer) are
// UILoaderSetup extensions registered by their libraries (CuiWidgets3dSetup / CuiWidgets3dBindings, CuiWidgetGroundRadarSetup) before this loader is built.
// UNIMPLEMENTED in the original sequence: the clipboard / IME objects.  The cursor interface (CuiLayer::CursorInterface) and the NetworkStatusManager
// listener (ErrorMessage -> message box) are created, and the root page's widget children are hidden with the "Console" page moved to the top.
// remove: application remove function -> CuiManagerManager::remove -> terminateIoWin -> delete the CuiIoWin -> sound canvas -> factories ->
// CuiLayer::remove.  update: reset request, CuiMessageBox::update, texture stamp, UIManager::Update, CuiMediator::updateAll,
// CuiManagerManager::update, texture canvas aging, CuiMediator::garbageCollect(false), application update function.
#ifndef SWG_CLIENT_USERINTERFACE_CUIMANAGER_H
#define SWG_CLIENT_USERINTERFACE_CUIMANAGER_H

#include "UIString.h"
#include "UITypes.h"

#include <functional>
#include <string>

class CuiIoWin;
class CuiMessageBox;
class UICanvas;
class UIPage;
class UISoundCanvas;

namespace CuiManager
{
    // Reads one file of the UI tree ("ui/ui_root.ui", "ui/ui_font.inc", ...) into `text`; the client routes it through the TreeFile VFS.
    typedef std::function<bool(const std::string &name, std::string &text)> FileReader;

    struct InstallData
    {
        InstallData() : locale("en"), rootPageFile("ui/ui_root.ui"), width(0), height(0), createIoWin(false) {}
        std::string locale;           // the shared locale string the original copies into the UIManager
        std::string rootPageFile;     // from the configuration
        FileReader reader;
        int width, height;            // the size the root page is given (0: the render target size)
        // install also creates the CuiIoWin and opens it on the IoWinManager stack.  The original always does; it is opt-in here because
        // the IoWinManager must be installed first.
        bool createIoWin;
    };

    bool install(const InstallData &data);      // false when the root page could not be loaded
    void remove();
    bool isInstalled();

    // the implementation hooks of the application layer -
    typedef void (*ImplementationInstallFunction)();
    typedef bool (*ImplementationTestFunction)(std::string &);
    typedef void (*ImplementationUpdateFunction)(float);
    // installFunc runs at the end of install, removeFunc at the start of remove, updateFunc at the end of every update
    void setImplementationInstallFunctions(ImplementationInstallFunction installFunc, ImplementationInstallFunction removeFunc, ImplementationUpdateFunction updateFunc);
    void setImplementationTestFunction(ImplementationTestFunction testFunc);

    // ---- the update steps owned by other libraries --------------------------------------------------------------------------------------------------------
    // CuiManager::update calls six manager updates that belong to other libraries, each identified by the address of the original function: the
    // CuiMessageQueueManager update (after the message boxes), the CuiLoginManager update (before the UIManager clock), three between
    // CuiMediator::updateAll and CuiManagerManager::update, and a 5 second timer (after the canvas sweep).  The owning library plugs its function in here;
    // a step without a function is logged once as UNIMPLEMENTED.  `false` when the original has no such step.
    typedef void (*UpdateStepFunction)(float elapsedSeconds);
    bool setUpdateStep(unsigned int address, UpdateStepFunction step);
    UpdateStepFunction getUpdateStep(unsigned int address);
    void clearUpdateSteps();

    // the NetworkStatusManager listener (CuiManager.cpp; created by install, deleted by remove) -
    // "ErrorMessage" from any emitter: the previous box of the listener closes and a modal information box shows "<error name> : <description>" (CuiMessageBox::createInfoBox
    // "NewbieTutorialRequest" with the request "changeMouseMode": the CuiIoWin reports the next change of the pointer mode (CuiIoWin::setModeCallback) with a
    // reliable NewbieTutorialResponse("changeMouseMode"), which the application sends through GameNetwork::send.
    struct NetworkStatusHooks
    {
        std::function<void(const std::string &response)> sendNewbieTutorialResponse;
        // test seams (null: the production functions) -- the information box CuiMessageBox::createInfoBox (modal, no callback) and the CuiIoWin (getIoWin)
        std::function<CuiMessageBox *(const UIString &text)> createInfoBox;
        std::function<CuiIoWin *()> getIoWin;
    };
    NetworkStatusHooks &networkStatusHooks();
    bool hasNetworkStatusListener();
    // what install / remove do for the listener, also callable alone
    void installNetworkStatusListener();
    void removeNetworkStatusListener();
    const CuiMessageBox *getNetworkStatusMessageBox();          // the box the listener shows now (null: none)

    // ---- the IoWin and the input claims ---------------------------------------------------------------------------------------------------------------
    CuiIoWin *getIoWin();                       // global; null when install did not create it
    void raiseToTop();                          // closes and re-opens the CuiIoWin so it is on top of the IoWinManager stack
    void terminateIoWin();                      // closes the CuiIoWin for good and stops all sounds
    bool getPointerInputActive();               // true while a message box is open, else the CuiIoWin pointer state
    bool getInputToggleActive();
    bool getPointerToggledOn();
    void requestPointer(bool b);
    void requestKeyboard(bool b);
    bool getPointerMotionCapturedByUiX();       // flag (set through the InputManager)
    bool getPointerMotionCapturedByUiY();       // flag
    float getCameraInertia();
    void setCameraInertia(float f);             // a change flashes the dead zone
    void requestReset();                        // flag: the next update removes and installs again
    // an "@table:key" reference goes through the UIManager string factories, any other non-empty text through the CuiLayer::StringFactory;
    // empty text is false.  The second overload returns the text (empty when it could not be found).
    bool getLocalizedString(const std::string &name, UIString &dest);
    UIString getLocalizedString(const std::string &name);
    void exitGame(bool confirmed);              // confirmed -> deactivate every screen and close the IoWin; else the YesNo box "ui:confirm_exit_game" (CuiMessageBox::createYesNoBox), whose Yes answer calls exitGame(true)
    void resetLocalizedStrings();
    void restartMusic(bool onlyIfNotPlaying);
    void stopMusic(float fadeout);
    // plays a UI effect named by text -- the server's UiPlayEffect message (ObjController 0x401).  The text is split at " ," with "=:+" as tokens of their own
    // "page=<mediator>" selects the page (the root page without it; a missing mediator is a warning and the root page stays), "active=true" shows the page ("active=x" hides it),
    // "reset=true" cancels every effector below the page, otherwise "effect=<name>" finds the effector in the page's CodeData (a property naming a path, else a child of that
    // name) and runs it, or cancels it with "cancel=true"; "<property>=<value>" tokens set the effector's properties first.  A key matches a token that STARTS with it, a
    // value is true when it starts with "true" (case sensitive).
    void playUiEffect(const std::string &effectText);

    // The claims the mediators and message boxes make.  CuiMediator keeps three counts (pointer, keyboard, toggle); these functions
    // re-derive the CuiIoWin state from them.
    namespace InputManager
    {
        void updatePointerInputActive();
        void updateKeyboardInputActive();
        void updateInputToggleActive();
        void setPointerMotionCapturedByUiX(bool b);
        void setPointerMotionCapturedByUiY(bool b);
    }

    UIPage *getRootPage();
    UICanvas *getEngineCanvas();
    UISoundCanvas *getSoundCanvas();

    // the UI part: stamps the canvas use time, advances the UI clocks (UIManager::Update keeps its own millisecond time base, like
    // the original; elapsedSeconds is not used), unloads texture canvases not used for 10 s / 300 frames
    void update(float elapsedSeconds, float totalSeconds, int frameNumber);

    // UIManager::Render onto the engine canvas between BeginRendering / EndRendering; the batch is flushed to the device before returning
    // The canvas side managers renders before UIManager::Render: CuiTextManager::render, CuiTextManager::resetQueue and
    // CuiChatBubbleManager::render with the game camera.  They live in libraries above this one; the application plugs the three calls in as one function.
    typedef void (*RenderStepFunction)(UICanvas &canvas);
    void setPreRenderStep(RenderStepFunction step);
    // The end (after the UI went out and the fill mode is back): the game side puts back what its pre render step changed (the player's skeletal appearance
    // gets its show mesh flag forced on while the UI draws, so that the avatar / paperdoll widgets show the player in first person view as well).  The debug-only
    // ClientRegionManager::render (flag ClientGame/drawClientRegions) is not part of it.
    void setPostRenderStep(RenderStepFunction step);
    // flag ClientUserInterface/textDropShadow (registered by install, default on): the UI text drop shadows are switched to it while the text manager and the chat bubbles
    // are queued and back to the value they had before UIManager::Render
    bool getTextDropShadow();
    void render();
}

#endif
