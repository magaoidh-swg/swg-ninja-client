// CuiPopupHelp.h -- the new-player help balloon: a small page with a text, a "next" button and four corner pointers, placed beside the widget it explains by trying the
// four corners of that widget (nw / ne / sw / se) in order of preference.  A page lists its balloons in a "PopupHelp" data source (CuiMediator starts them with
// startPopupHelp, steps on with onPopupHelpClose); this class is the mediator the factory creates under "PopupHelp" (page "/craft.help", duplicateOnly).
//
//
// The 2005 client's host seams (CuiMediatorHost::Services popupHelpSetData / popupHelpAutoPosition / popupHelpSetForceClose) are bound by
// installHostSeams. Scripts (scriptPre / scriptPost) go through UIManager::ExecuteScript.
#ifndef SWG_CLIENT_USERINTERFACE_CUIPOPUPHELP_H
#define SWG_CLIENT_USERINTERFACE_CUIPOPUPHELP_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UIString.h"

#include <utility>

class CuiPopupHelpData;
class UIButton;
class UIText;
class UIWidget;

class CuiPopupHelp : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "PopupHelp" (CuiMediatorTypes, 0x18...)
    static const char *const PagePath;           // "/craft.help"

    explicit CuiPopupHelp(UIPage &page);

    bool setData(CuiMediator &parentMediator, const CuiPopupHelpData &data);
    void forceNext();                                                                 // okNext := true, activate, close through the workspace
    void autoPosition();
    void setForceClose(bool b);

    virtual void OnButtonPressed(UIWidget *context);
    virtual bool close();
    virtual void update(float deltaTimeSecs);

    // binds CuiMediatorHost::services().popupHelpSetData / popupHelpAutoPosition / popupHelpSetForceClose to this class
    static void installHostSeams();

    // The placement rule of one corner (without the widget access), exposed for the tests: the rectangle (size `size`, anchored at the target's world rectangle
    // `target`) for corner `desiredPosition` clamped to the parent of size `parentSize`, and the outcome -- first: the balloon fits without overlapping the target's centre,
    // second: the corner to try instead (or the corner itself when it fits).  `rect` is the final rectangle; the pointer corners shown are derived from `second`.
    struct Placement
    {
        bool fits;
        int next;
        UIRect rect;
    };
    static Placement computePlacement(int desiredPosition, const UISize &parentSize, const UISize &size, const UIRect &target);

    // read-only views for the tests
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIWidget *getPointerSW() const { return m_ptrSW; }
    UIWidget *getPointerNW() const { return m_ptrNW; }
    UIWidget *getPointerNE() const { return m_ptrNE; }
    UIWidget *getPointerSE() const { return m_ptrSE; }
    UIText *getText() const { return m_text; }
    UIWidget *getTarget() const { return m_target; }
    int getDesiredPosition() const { return m_desiredPosition; }
    CuiMediator *getParentMediator() const { return m_parentMediator; }
    bool getOkNext() const { return m_okNext; }
    bool getForceClose() const { return m_forceClose; }
    const UIString &getScriptPost() const { return m_scriptPost; }
    static int getPopupCount();

protected:
    virtual ~CuiPopupHelp();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiPopupHelp(const CuiPopupHelp &);
    CuiPopupHelp &operator=(const CuiPopupHelp &);

    std::pair<bool, int> autoPosition(int desiredPosition, bool force);

    UIButton *m_buttonNext;                                                           // +88  "buttonNext" (optional)
    UIWidget *m_ptrSW;                                                                // +8c  "ptrSW"
    UIWidget *m_ptrNW;                                                                // +90  "ptrNW"
    UIWidget *m_ptrNE;                                                                // +94  "ptrNE"
    UIWidget *m_ptrSE;                                                                // +98  "ptrSE"
    bool m_okNext;                                                                    // +9c
    UIWidget *m_target;                                                               // +a0
    int m_desiredPosition;                                                            // +a4
    CuiMediator *m_parentMediator;                                                    // +a8
    UIText *m_text;                                                                   // +ac  "text"
    UIString m_scriptPost;                                                            // +b0
    bool m_forceClose;                                                                // +bc
};

#endif
