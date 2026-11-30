// UIMenuContext.h -- the UIManager's context-widget stack (popup menus, radial menu pop-ups): the "InvisibleContextPage" that is laid over the root page
// and holds the open context widgets, newest first.
#ifndef SWG_CLIENT_UIMENU_UIMENUCONTEXT_H
#define SWG_CLIENT_UIMENU_UIMENUCONTEXT_H

class UIPage;
class UIWidget;

namespace UIMenuContext
{
    // how PushContextWidget places the widget around its current location (the switch); 0 = leave it
    enum Placement { P_None = 0, P_Center, P_TopLeft, P_Left, P_BottomLeft, P_Bottom, P_BottomRight, P_Right, P_Top };

    void SetKeystrokePopsContext(bool b);
    bool GetKeystrokePopsContext();

    // holds `widget` (Attach(0)), pops it (and everything newer) if it is already on the stack, creates / attaches the context page on first use
    // adds the widget at the top, shows / enables / links / focuses it and places it (`clipToParent` keeps it inside the context page)
    void PushContextWidget(UIWidget *widget, int placement, bool clipToParent);

    // pops `upTo` and every widget newer than it from the stack (all of them for null); hides and disables them, removes them from the context page
    // releases the hold taken by PushContextWidget, and detaches the (then empty) context page. Not re-entrant, as in the original.
    void PopContextWidgets(UIWidget *upTo);

    UIPage *GetContextPage();

    // UIManager::PopContextWidgetsNextFrame: holds `widget` (Attach(0)) in the pending list; null is a valid entry (pop everything).
    void PopContextWidgetsNextFrame(UIWidget *widget);
    // the tail of the UIManager per-frame routine: pops every pending widget (a null entry pops the whole stack; a widget only while something else still
    // references it), releases the hold and empties the list. UIManager::Notify (every UI clock step) runs it through the context stack hook.
    void UpdatePendingPops();
    int GetPendingPopCount();

    // UIManager::PlaySound: plays the named UI sound. A handler (tests) receives the requests; with none installed they go to UIManager::PlaySound, i.e.
    // the UI sound canvas of the CUI layer.
    typedef void (*SoundHandler)(const char *soundName);
    void SetSoundHandler(SoundHandler handler);
    void PlaySound(const char *soundName);
}

#endif
