// SwgCuiDroidCommand.h -- the droid command screen ("WS_DroidCommand", page "/PDA.droidcommand"): two lists -- what the player can put on a droid (the program chips he carries
// and the droid commands he knows) on the left, what the droid has loaded on the right -- Load / Unload / Cancel / OK buttons, a description text per list and a volume bar that
// shows how much of the droid's datapad the loaded programs fill and how much the selected program would add.  OK summarises the changes in a confirmation box and sends them to
// the server (controller message 0x435, DroidCommandProgrammingMessage).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMAND_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMAND_H

#include "ClientObject.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "Watcher.h"

#include <set>
#include <string>
#include <vector>

class CuiMessageBox;
class UIButton;
class UIList;
class UIPage;
class UIText;
class UIWidget;
struct UIMessage;
namespace MessageDispatch { class Callback; }

class SwgCuiDroidCommand : public UIEventCallback, public CuiMediator
{
public:
    typedef ClientObject::Messages::ContainerMsg ContainerMsg;

    static const char *const MediatorName;                                                          // "WS_DroidCommand"
    static const char *const PagePath;                                                              // "/PDA.droidcommand"

    explicit SwgCuiDroidCommand(UIPage &page);

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                                // slot 0: a double click on a list presses Load / Unload (false = handled)
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // CuiMediator
    virtual void update(float deltaTimeSecs);

    // the droid control device the screen programs (a Watcher: the droid may go away).  Rebuilds the item set, the lists and the volume bar and requests the
    // attributes of the droid's command items.
    void setDroidControlDevice(ClientObject *droidControlDevice);
    ClientObject *getDroidControlDevice() const { return m_droidControlDevice.getPointer(); }

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------------------------
    void clearData();                                                                               // both lists and both descriptions emptied, the data is no longer built
    void buildData();                                                                               // the chips of the player and the items of the droid collected, both lists filled, the states set
    void rebuildData();                                                                             // clearData, buildData
    void addSelectedLeftCommandToRightList();                                                       // the selected row of the left list goes to the right list
    void removeSelectedRightCommandFromRightList();                                                 // the selected row of the right list is taken off
    void updateCommandStates();                                                                     // the "loaded" marker of the left rows whose command is on the droid
    void addCommandsToLeftList();                                                                   // the droid commands of the player, sorted by their localized names
    void addChipsInInventoryToLeftList();                                                           // the program chips of the player
    void addDroidCommandsToRightList();                                                             // the command items of the droid
    void buildDroidProgrammingChipsInDroidDatapad();                                                // the command items in the droid's datapad
    void sendDataToServer();                                                                        // the OK button: collects the changes and asks for confirmation
    bool isChipCurrentlyInDroid(const NetworkId &chip);                                             // also empties the droid item set, like the original
    bool chipWillBeInDroid(const NetworkId &chip) const;
    // sizes the volume bar and the delta bar.  The rows of the right list fill the bar; the program of `commandNameCurrentlySelected` is the delta when
    // `listCurrentlySelected` is the left list (the selection that could be loaded) or the highlighted row of the right list.  false when the droid has no datapad volume or the
    // programs do not fit.
    bool recalculateVolumes(const UIList *listCurrentlySelected, const std::string &commandNameCurrentlySelected);
    void setLocalizedNameForChip(const NetworkId &chip, const Unicode::String &text);               // the row of the chip in either list gets a new text
    void removeChipFromLists(const NetworkId &chip);                                                // the attributes of the chip never came -- its rows go
    void onObjectAddedToContainer(const ContainerMsg &payload);                                     // ClientObject::Messages::AddedToContainer
    void onObjectRemovedFromContainer(const ContainerMsg &payload);                                 // ClientObject::Messages::RemovedFromContainer
    void addChipCallback(const CuiMessageBox &box);                                                 // the "load a chip" question was answered
    void removeChipCallback(const CuiMessageBox &box);                                              // the "unload a command" question was answered
    void sendDataToServerChipCallback(const CuiMessageBox &box);                                    // the confirmation of the changes was answered
    void addCommand(UIList &list, const Unicode::String &text, const std::string &name);            // list->AddRow, then OnGenericSelectionChanged(list)
    void removeCommand(UIList &list, unsigned int row);                                             // list->RemoveRow, then OnGenericSelectionChanged(list)

    // the chips of the player: below `containerObject` (recursive) / of the whole player (the set is rebuilt)
    static void buildDroidProgrammingChipsInInventory();
    static void buildDroidProgrammingChipsInInventoryRecursive(const ClientObject &containerObject);

    UIList *getListLeft() const { return m_listLeft; }
    UIList *getListRight() const { return m_listRight; }
    UIButton *getButtonLoad() const { return m_buttonLoad; }
    UIButton *getButtonUnload() const { return m_buttonUnload; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIText *getTextLeft() const { return m_textLeft; }
    UIText *getTextRight() const { return m_textRight; }
    UIPage *getVolumeHolster() const { return m_volumeHolster; }
    UIPage *getVolumeBar() const { return m_volumeBar; }
    UIPage *getVolumeBarDelta() const { return m_volumeBarDelta; }

    // ---- the process-wide state (read-only for the tests) -------------------------------------------------------------------------------------------------------------------
    static const std::set<NetworkId> &getChipsWithUnknownStatus();
    static const std::vector<NetworkId> &getChipsToRemove();
    static const std::vector<NetworkId> &getChipsToAdd();
    static const std::vector<std::string> &getCommands();
    static const std::set<NetworkId> &getDroidProgrammingChipsInDroidDatapad();
    static const std::set<NetworkId> &getDroidProgrammingChipsInInventory();
    static bool isDataBuilt();
    static bool isUpdatingListSelections();
    static float getCurrentTimer();
    static float getTimeSinceRequest();
    static void resetStateForTests();

    static const float PendingPollSeconds;                                                          // 0.5f: the awaited chips are polled this often (compared in update)
    static const float PendingGiveUpSeconds;                                                        // 10.0f: after this long the awaited chips are dropped from the lists

protected:
    virtual ~SwgCuiDroidCommand();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiDroidCommand();
    SwgCuiDroidCommand(const SwgCuiDroidCommand &);
    SwgCuiDroidCommand &operator=(const SwgCuiDroidCommand &);

    MessageDispatch::Callback *m_callback;                                                          // +0x88
    UIList *m_listLeft;                                                                             // +0x8C  "listLeft"
    UIList *m_listRight;                                                                            // +0x90  "listRight"
    UIButton *m_buttonLoad;                                                                         // +0x94  "buttonLoad"
    UIButton *m_buttonUnload;                                                                       // +0x98  "buttonUnload"
    UIButton *m_buttonCancel;                                                                       // +0x9C  "buttonCancel"
    UIButton *m_buttonOk;                                                                           // +0xA0  "buttonOk"
    UIText *m_textLeft;                                                                             // +0xA4  "textLeft"
    UIText *m_textRight;                                                                            // +0xA8  "textRight"
    Watcher<ClientObject> m_droidControlDevice; // 0xAC (vptr), the droid at +0xB0
    UIPage *m_volumeHolster;                                                                        // +0xB4  "volumeHolster"
    UIPage *m_volumeBar;                                                                            // +0xB8  "volumeBar"
    UIPage *m_volumeBarDelta;                                                                       // +0xBC  "volumeBarDelta"
};

#endif
