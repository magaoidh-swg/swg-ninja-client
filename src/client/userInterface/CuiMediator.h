// CuiMediator.h -- the base class of every UI page controller: owns the page, its CodeData, the optional close / maximize / minimize buttons and popup
// help check box, the active / input-claim state machine and the process-wide mediator list.
//
// Original object layout (x86, 0x84 bytes; this reconstruction keeps the member ORDER and records the offsets, it does not keep the binary layout because the
// UI classes it points at are native C++17 objects):
//   +00 vptr   +04 std::string name   +10 UIPage &page   +14 UIData *codeData   +18 const char *previousMediator   +1c uint states   +20 icon
//   +24 UIFloatPoint *lockedAspectRatio   +28 UIRect *restoreRect   +2c CuiWorkspace *workspace   +30 closeButton   +34 maximizeButton   +38 minimizeButton
//   +3c MediatorEventCallback *   +40 int refcount   +44 UISize startSize   +4c popup help mediator   +50 vector<CuiPopupHelpData> *   +54 popup help check box
//   +58 int popupHelpIndex (-1)   +5c UIRect lastRect   +6c vector<pair<UIBaseObject *, bool>> *objectCallbacks   +70 widgetToFocus   +74 CachedNetworkId *
//   +78 float maxRangeFromObject (-1)   +7c float lastObjectCheckTime   +80 bool showFocusedGlowRect (true)
// Virtual slots: 0 maximize  1 restore  2 close  3 test  4 update  5 saveSettings
//   6 loadSettings  7 handleMediatorPropertiesChanged  8 destructor  9 performActivate  10 performDeactivate
//   11 getCallbackObject (a dynamic_cast of `this` to UIEventCallback).
#ifndef SWG_CLIENT_USERINTERFACE_CUIMEDIATOR_H
#define SWG_CLIENT_USERINTERFACE_CUIMEDIATOR_H

#include "CuiMediatorHost.h"
#include "UIEventCallback.h"
#include "UITypeID.h"
#include "UITypes.h"

#include <string>
#include <utility>
#include <vector>

class CachedNetworkId;
class NetworkId;
class UIBaseObject;
class UIPage;
class UIWidget;

class CuiMediator
{
public:
    enum MediatorStates
    {
        MS_iconifiable = 0x0000001,
        MS_maximizable = 0x0000002,
        MS_closeable = 0x0000004,
        MS_movable = 0x0000008,
        MS_resizable = 0x0000010,
        MS_maximized = 0x0000020,
        MS_iconified = 0x0000040,
        MS_enabled = 0x0000080,
        MS_pointerActive = 0x0000100,
        MS_keyboardActive = 0x0000200,
        MS_toggleActive = 0x0000400,
        MS_active = 0x0000800,
        MS_stickyVisible = 0x0001000,
        MS_wasVisible = 0x0002000,
        MS_closeDeactivates = 0x0004000,
        MS_updating = 0x0008000,
        MS_settingsEnabled = 0x0010000,
        MS_settingsLoaded = 0x0020000,
        MS_settingsAutoSize = 0x0040000,
        MS_settingsAutoLoc = 0x0080000,
        MS_hasStartSize = 0x0100000,
        MS_hasStartedPopupHelp = 0x0200000,
        MS_closeNextFrame = 0x0400000,
        MS_openNextFrame = 0x0800000,
        MS_popupHelpOk = 0x1000000,
        MS_getsKeyboardInput = 0x2000000
    };

    struct ButtonPaths
    {
        static const char *const Close;               // "ButtonClose"
        static const char *const MaximizeRestore;     // "ButtonMaximize"
        static const char *const Minimize;            // "ButtonMinimize"
    };

    // The state a new mediator starts with: iconifiable | maximizable | movable | resizable | settingsEnabled | popupHelpOk (constant)
    static const unsigned int InitialStates = 0x0101001bu;

    CuiMediator(const char *mediatorDebugName, UIPage &newPage);

    // ---- activation -----------------------------------------------------------------------------------------------------------------------------
    void activate(const char *previousMediator = nullptr);
    void deactivate();
    bool isActive() const { return hasState(MS_active); }
    UIPage &getPage() { return m_thePage; }
    const UIPage &getPage() const { return m_thePage; }

    // input claims
    bool getInputToggleActive() const { return hasState(MS_toggleActive); }
    bool getKeyboardInputActive() const { return hasState(MS_keyboardActive); }
    bool getPointerInputActive() const { return hasState(MS_pointerActive); }
    static int getCountInputToggleActive() { return ms_countToggle; }
    static int getCountKeyboardInputActive() { return ms_countKeyboard; }
    static int getCountPointerInputActive() { return ms_countPointer; }
    static void incrementKeyboardInputActiveCount(int num);
    static void incrementPointerInputActiveCount(int num);

    const char *getPreviousMediator() const { return m_previousMediator; }
    void setPreviousMediator(const char *mediator) { m_previousMediator = mediator; }

    // ---- states ---------------------------------------------------------------------------------------------------------------------------------
    unsigned int getStates() const { return m_states; }
    bool hasState(MediatorStates s) const { return (m_states & static_cast<unsigned int>(s)) != 0; }
    bool isIconifiable() const { return hasState(MS_iconifiable); }
    bool isMaximizable() const { return hasState(MS_maximizable); }
    bool isCloseable() const { return hasState(MS_closeable); }
    bool isMovable() const { return hasState(MS_movable); }
    bool isResizable() const { return hasState(MS_resizable); }
    bool isMaximized() const { return hasState(MS_maximized); }
    bool isIconified() const { return hasState(MS_iconified); }
    bool isEnabled() const { return hasState(MS_enabled); }
    bool isStickyVisible() const { return hasState(MS_stickyVisible); }
    bool wasVisible() const { return hasState(MS_wasVisible); }
    bool isCloseDeactivates() const { return hasState(MS_closeDeactivates); }
    bool isUpdating() const { return hasState(MS_updating); }
    bool getSettingsEnabled() const { return hasState(MS_settingsEnabled); }
    bool isCloseNextFrame() const { return hasState(MS_closeNextFrame); }
    bool isOpenNextFrame() const { return hasState(MS_openNextFrame); }

    const UIRect &getRestoreRect() const { return *m_restoreRect; }
    void setRestoreRect(const UIRect &rect);
    void setShowFocusedGlowRect(bool on) { m_showFocusedGlowRect = on; }
    bool getShowFocusedGlowRect() const { return m_showFocusedGlowRect; }

    void setIconified(bool b);
    void setEnabled(bool b);
    void setStickyVisible(bool b);
    void setWasVisible(bool b);
    void setIsUpdating(bool b);
    void setSettingsEnabled(bool b);

    // ---- window operations ----------------------------------------------------------------------------------------------------------------------------
    virtual bool maximize();                                           // slot 0: remembers the rect, true when the mediator handled it (never here)
    virtual bool restore();
    virtual bool close();
    void open();
    void closeNextFrame();
    void openNextFrame();
    void closeThroughWorkspace();
    void maximizeThroughWorkspace();

    bool getLockedAspectRatio(UIFloatPoint &ratio) const;
    bool getIconLocation(UIPoint &loc) const;
    UIWidget *getIcon() const { return m_icon; }
    // `icon` is the workspace icon widget, `iconCallback` its UIEventCallback face (the original adds the icon's UIEventCallback base as the callback)
    void setIcon(UIWidget *icon, UIEventCallback *iconCallback);

    CuiWorkspaceHost *getContainingWorkspace() { return m_containingWorkspace; }
    void setContainingWorkspace(CuiWorkspaceHost *workspace);

    virtual bool test(std::string &result);

    // ---- reference counting and the process-wide list --------------------------------------------------------------------------------------------------
    int getRefCount() const { return m_refcount; }
    void fetch();
    void release();
    static void garbageCollect(bool force);
    static int getRemainingMediatorCount();
    // reconstruction diagnostics (no original counterpart): every mediator of the list as "<page name>[<debug name>] refs=<n> active=<0|1>"
    static void getMediatorCensus(std::vector<std::string> &result);
    static void updateAll(float deltaTimeSecs);
    static void debugPrintMediators(std::string &str);
    // mediators created but not yet part of the list (test / shutdown inspection)
    static size_t getPendingMediatorCount();
    // drops every list entry without deleting (the owner of the storage -- tests -- deletes through garbageCollect first)
    static void clearListsForShutdown();

    virtual void update(float deltaTimeSecs);                          // slot 4: out-of-range check of the associated object
    virtual void saveSettings() const;
    virtual void loadSettings();
    void setSettingsAutoSizeLocation(bool size, bool location);
    bool getStartSize(UISize &size);                                   // inline

    void raisePopupHelp();
    void onPopupHelpClose(CuiMediator &popupHelp, bool okNext);
    const std::string &getMediatorDebugName() const { return m_mediatorDebugName; }
    void setMediatorDebugName(const std::string &name) { m_mediatorDebugName = name; }   // string assign; the settings owner of the mediator, e.g. SwgCuiInventory

    void setAssociatedObjectId(const NetworkId &id);
    void setMaxRangeFromObject(float maxRange);

    // ---- CodeData ---------------------------------------------------------------------------------------------------------------------------------------
    // resolves the CodeData property `name` (a path from the page, or a direct child of the page) into an object of type `id`.  Missing / wrong-type
    // objects are FATAL unless `optional` (a missing object is then only a WARNING).
    UIBaseObject *getCodeDataObject(const UIBaseObject *theData, UITypeID id, const char *name, bool optional) const;
    // the typed wrappers: store into `var` when the object has type `id`; FATAL "Unable to find CodeData object '%s' from '%s'" unless optional
    template <typename T> T *getCodeDataObject(UITypeID id, T *&var, const char *name, bool optional) const
    {
        UIBaseObject *const result = getCodeDataObjectTyped(m_codeData, id, name, optional);
        if (result)
        {
            var = static_cast<T *>(result);
            return var;
        }
        return nullptr;
    }
    const UIBaseObject *getCodeData() const { return m_codeData; }

    // read-only views of the members the CodeData constructor fills in (used by the tests and by SwgCui screens that share the buttons)
    UIWidget *getButtonMaximizeRestore() const { return m_buttonMaximizeRestore; }
    UIWidget *getButtonMinimize() const { return m_buttonMinimize; }
    UIWidget *getCheckboxPopupHelp() const { return m_checkboxPopupHelp; }
    UIWidget *getWidgetToFocus() const { return m_widgetToFocus; }
    int getPopupHelpIndex() const { return m_popupHelpIndex; }
    int getPopupHelpDataCount() const { return m_popupHelpData ? static_cast<int>(m_popupHelpData->size()) : -1; }   // -1: no PopupHelp data source
    CuiMediator *getPopupHelp() const { return m_popupHelp; }
    const UIRect &getLastRect() const { return m_lastRect; }
    bool getCodeDataString(const char *name, UIString &value) const;

    virtual void handleMediatorPropertiesChanged() {}                  // slot 7 (empty)

    // UISmartPointer interface
    static void Lock(CuiMediator *obj) { if (obj) obj->fetch(); }
    static void Unlock(CuiMediator *obj) { if (obj) obj->release(); }

    // The hook the application / tests install the game-side services through (CuiMediatorHost.h)
    typedef CuiMediatorHost::Services Services;

protected:
    virtual ~CuiMediator();

    void setInputToggleActive(bool b);
    void setKeyboardInputActive(bool b);
    void setPointerInputActive(bool b);

    virtual void performActivate() {}
    virtual void performDeactivate() {}

    bool setState(MediatorStates s);
    bool removeState(MediatorStates s);
    bool setOrRemoveState(MediatorStates s, bool b);
    void setLockedAspectRatio(const UIFloatPoint &ratio);
    UIWidget *getButtonClose() { return m_buttonClose; }

    void registerMediatorObject(UIBaseObject &obj, bool activeCallbacks);
    bool isRegisteredMediatorObject(UIBaseObject &obj);

    void loadSizeLocation(bool doSize, bool doLocation);

    void startPopupHelp();
    void stopPopupHelp();
    // slot 11: this mediator as a UIEventCallback when the derived class is one, else nullptr
    virtual UIEventCallback *getCallbackObject();

private:
    CuiMediator();
    CuiMediator(const CuiMediator &);
    CuiMediator &operator=(const CuiMediator &);

    void updatePopupHelp(float deltaTimeSecs);
    UIBaseObject *getCodeDataObjectTyped(const UIBaseObject *theData, UITypeID id, const char *name, bool optional) const;   // family

    class MediatorEventCallback;
    friend class MediatorEventCallback;

    typedef std::pair<UIBaseObject *, bool> ObjectCallbackData;
    typedef std::vector<ObjectCallbackData> ObjectCallbackVector;
    typedef std::vector<UIBaseObject *> PopupHelpDataVector;

    std::string m_mediatorDebugName;              // +04
    UIPage &m_thePage;                            // +10
    UIBaseObject *m_codeData;                     // +14
    const char *m_previousMediator;               // +18
    unsigned int m_states;                        // +1c
    UIWidget *m_icon;                             // +20
    UIEventCallback *m_iconCallback;              // (icon + 0x128 in the original)
    UIFloatPoint *m_lockedAspectRatio;            // +24
    UIRect *m_restoreRect;                        // +28
    CuiWorkspaceHost *m_containingWorkspace;      // +2c
    UIWidget *m_buttonClose;                      // +30
    UIWidget *m_buttonMaximizeRestore;            // +34
    UIWidget *m_buttonMinimize;                   // +38
    MediatorEventCallback *m_eventCallback;       // +3c
    int m_refcount;                               // +40
    UISize m_startSize;                           // +44
    CuiMediator *m_popupHelp;                     // +4c
    PopupHelpDataVector *m_popupHelpData;         // +50 (the original keeps CuiPopupHelpData copies; here the UIData entries of the PopupHelp data source)
    UIWidget *m_checkboxPopupHelp;                // +54
    int m_popupHelpIndex;                         // +58
    UIRect m_lastRect;                            // +5c
    ObjectCallbackVector *m_objectCallbackVector; // +6c
    UIWidget *m_widgetToFocus;                    // +70
    CachedNetworkId *m_associatedObjectId;        // +74
    float m_maxRangeFromObject;                   // +78
    float m_lastObjectCheckTime;                  // +7c
    bool m_showFocusedGlowRect;                   // +80

    static int ms_countPointer;
    static int ms_countKeyboard;
    static int ms_countToggle;
};

#endif
