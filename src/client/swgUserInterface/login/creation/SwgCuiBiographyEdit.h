// SwgCuiBiographyEdit.h -- the administrator's biography editor (workspace page "WS_BiographyEdit", /pda.EditBiography): shows the biography of a nearby player,
// lets an administrator change it and sends the change as the "setBiographyAdmin" command.  Everything is gated by the [ClientGame] administrator switch.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 CachedNetworkId player (0x10) | +0x98 textBiography | +0x9c textCharacterName | +0xa0 textStatus | +0xa4 buttonSave
//   | +0xa8 buttonCancel | +0xac UIColor edit color | +0xb0 status | +0xb4 timeout (5.0) | +0xb8 elapsed | +0xbc MessageDispatch::Callback *.
//   (This reconstruction keeps the member ORDER, not the binary layout.)
// The player objects, the command queue and the biography flags are reached through SwgCuiCreationHost; the server's answer is the transceiver below
// (PlayerCreatureController::Messages::BiographyRetrieved in the original).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIBIOGRAPHYEDIT_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIBIOGRAPHYEDIT_H

#include "CuiMediator.h"
#include "UITypes.h"
#include "UIEventCallback.h"

#include <cstdint>
#include <memory>
#include <utility>

class UIButton;
class UIPage;
class UIText;
namespace MessageDispatch
{
    class Callback;
}

class SwgCuiBiographyEdit : public CuiMediator, public UIEventCallback
{
public:
    // The enum is the original's status byte at +0xb0: 0 none, 1 failed, 2 waiting, 3 timed out, 4 success.
    enum BiographyEditStatus { BES_none = 0, BES_failed = 1, BES_waiting = 2, BES_timedout = 3, BES_success = 4 };

    struct Messages
    {
        // Payload = (the owner's network id, the PlayerObject * the biography belongs to); emitted with Transceiver<const Payload &, BiographyRetrieved>
        struct BiographyRetrieved { typedef std::pair<int64_t, const void *> Payload; };
    };

    explicit SwgCuiBiographyEdit(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    void onBiographyRetrieved(const std::pair<int64_t, const void *> &msg);
    // the emit of PlayerCreatureController::Messages::BiographyRetrieved to this tag (the transceiver of the original has the editor, the examine page, the character sheet and
    // the community character page as receivers; PlayerMessageBindings::biographyRetrieved emits the other three tags)
    static void emitBiographyRetrieved(int64_t ownerId, const void *player);
    bool requestBiography(int64_t playerId);

    // views for the tests
    BiographyEditStatus getStatus() const { return m_status; }
    float getElapsed() const { return m_elapsed; }
    int64_t getPlayer() const { return m_player; }
    UIText *getBiographyText() const { return m_biographyText; }
    UIText *getCharacterName() const { return m_characterName; }
    UIText *getPageStatus() const { return m_pageStatus; }
    UIButton *getSaveButton() const { return m_saveButton; }
    UIButton *getCancelButton() const { return m_cancelButton; }
    void setStatus(BiographyEditStatus status) { m_status = status; }
    void setPlayer(int64_t player) { m_player = player; }

protected:
    virtual ~SwgCuiBiographyEdit();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiBiographyEdit();
    SwgCuiBiographyEdit(const SwgCuiBiographyEdit &);
    SwgCuiBiographyEdit &operator=(const SwgCuiBiographyEdit &);

    int64_t m_player;                                                  // +0x88  CachedNetworkId
    UIText *m_biographyText;                                           // +0x98  "textBiography"
    UIText *m_characterName;                                           // +0x9c  "textCharacterName"
    UIText *m_pageStatus;                                              // +0xa0  "textStatus"
    UIButton *m_saveButton;                                            // +0xa4  "buttonSave"
    UIButton *m_cancelButton;                                          // +0xa8  "buttonCancel"
    UIColor m_editColor;                                               // +0xac
    BiographyEditStatus m_status;                                      // +0xb0
    float m_timeout;                                                   // +0xb4  5.0 seconds
    float m_elapsed;                                                   // +0xb8
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xbc
};

#endif
