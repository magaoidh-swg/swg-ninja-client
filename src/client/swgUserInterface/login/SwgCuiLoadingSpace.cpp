// SwgCuiLoadingSpace.cpp -- see SwgCuiLoadingSpace.h.
#include "SwgCuiLoadingSpace.h"
#include "Log.h"

#include "CuiLoadingManager.h"
#include "Fatal.h"
#include "StringId.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoginHost.h"
#include "UIButton.h"
#include "UIClockNotifier.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIPie.h"
#include "UIText.h"

#include <cstdio>

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    // the default picture (string, referenced; the file name includes the extension in this build) and the two default string ids
    // "loading/tips" "city_map", "loading/tipcms_n" "city_map"; the table name really reads "tipcms_n"
    const char *const kDefaultPicture = "loading/space/images/space_load_escapepod.dds";

    StringId defaultTextId() { return StringId("loading/tips", "city_map"); }
    StringId defaultTitleId() { return StringId("loading/tipcms_n", "city_map"); }

    // UIText::Clear
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    UIString toUi(const std::string &s) { return UIString(s.begin(), s.end()); }

    // StringId::localize: the localized text, empty when the table has no such entry
    UIString localized(const StringId &id)
    {
        Unicode::String text;
        if (!id.localize(text))
            return UIString();
        return UIString(text.begin(), text.end());
    }

    // TreeFile::exists on "texture/" + name + ".dds"; assumed to exist without a file system hook
    bool textureExists(const std::string &name)
    {
        const SwgCuiLoginHost::Services &services = SwgCuiLoginHost::services();
        return services.isTerrainFileValid ? services.isTerrainFileValid("texture/" + name + ".dds") : true;
    }

}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiLoadingSpace::SwgCuiLoadingSpace(UIPage &page)
: CuiMediator("SwgCuiLoadingSpace", page),
  UIEventCallback(),
  m_clockListener(*this),
  m_textScreenshotName(nullptr),
  m_text(nullptr),
  m_pie(nullptr),
  m_backButton(nullptr),
  m_screenshot(nullptr),
  m_textProgress(nullptr)
{
    getCodeDataObject(TUIText, m_textScreenshotName, "screenshotname", false);
    getCodeDataObject(TUIText, m_text, "text", false);
    getCodeDataObject(TUIPie, m_pie, "pie", false);                           // a UIPie, else Fatal
    getCodeDataObject(TUIButton, m_backButton, "backbutton", false);
    getCodeDataObject(TUIImage, m_screenshot, "screenshot", false);
    getCodeDataObject(TUIText, m_textProgress, "textprogress", false);
    clearText(*m_textScreenshotName);
    clearText(*m_text);
    clearText(*m_textProgress);
    registerMediatorObject(*m_backButton, true);
}

SwgCuiLoadingSpace::~SwgCuiLoadingSpace()
{
    m_textScreenshotName = nullptr;
    m_text = nullptr;
    m_pie = nullptr;
    m_backButton = nullptr;
    m_screenshot = nullptr;
    m_textProgress = nullptr;
    // not in the original (its destructor leaves the listener to the clock): a page destroyed while shown must not keep a dangling per-frame listener
    UIClockNotifier::server().StopListening(&m_clockListener);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoadingSpace::performActivate()
{
    setKeyboardInputActive(true);
    update();
    if (host().renderUiOnce)
        host().renderUiOnce();
    UIClockNotifier::server().ListenPerFrame(&m_clockListener);
    if (host().setCharacterSelectedFlag)
        host().setCharacterSelectedFlag(true);
    CuiLoadingStages::setLoadingGroundShowing(true);
    CuiLoadingManager::setFirstLoadingScreenHasBeenShown(true);
    // diagnostic (not in the original), added when the character selection was visible through this page: log the page and its visible siblings,
    // in draw order (later is drawn on top)
    {
        const UIPage &page = getPage();
        Log::write("[loaddiag] %s visible=%d opacity=%g size=%ldx%ld", page.GetFullPath().c_str(), page.IsVisible() ? 1 : 0,
                     static_cast<double>(page.GetOpacity()), static_cast<long>(page.GetWidth()), static_cast<long>(page.GetHeight()));
        if (const UIWidget *const parent = page.GetParentWidget())
        {
            UIBaseObject::UIObjectList siblings;
            parent->GetChildren(siblings);
            for (UIBaseObject::UIObjectList::const_iterator it = siblings.begin(); it != siblings.end(); ++it)
            {
                const UIWidget *const widget = ((*it) && (*it)->IsA(TUIWidget)) ? static_cast<const UIWidget *>(*it) : nullptr;
                if (widget && widget->IsVisible())
                    Log::write("[loaddiag]   visible sibling %s opacity=%g", widget->GetFullPath().c_str(), static_cast<double>(widget->GetOpacity()));
            }
        }
    }
}

void SwgCuiLoadingSpace::performDeactivate()
{
    setKeyboardInputActive(false);
    UIClockNotifier::server().StopListening(&m_clockListener);
    CuiLoadingStages::setLoadingGroundShowing(false);
}

void SwgCuiLoadingSpace::OnButtonPressed(UIWidget *context)
{
    if (context != m_backButton)
        return;
    deactivate();
    if (host().setCharacterSelectedFlag)
        host().setCharacterSelectedFlag(false);
    if (host().disconnectConnectionServer)
        host().disconnectConnectionServer();
    CuiLoadingManager::setFullscreenLoadingEnabled(false);
    if (host().hasScene && host().hasScene() && host().quitScene)
        host().quitScene();                                                   // (*scene)->vtable[3]() on the current scene
}

void SwgCuiLoadingSpace::ClockListener::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    m_owner.tick();
}

void SwgCuiLoadingSpace::tick()                                               // the body of the clock notification
{
    if (m_textProgress)
    {
        const Unicode::String &loading = CuiLoadingManager::getFullscreenLoadingString();
        // as in the original, the loading string is compared with the text of the member at +0x90 ("text") while the text of +0xa0 ("textprogress") is replaced
        const UIString current = UIString(loading.begin(), loading.end());
        if (!m_text || m_text->GetText() != current)
            m_textProgress->SetText(current);
    }
    update();
}

void SwgCuiLoadingSpace::update()
{
    const int percent = CuiLoadingManager::getFullscreenLoadingPercent();
    if (m_pie)                                                                // the original calls it unconditionally (the constructor's lookup is Fatal without a pie)
        m_pie->SetValue(static_cast<float>(percent) * 0.01f);                 // UIPie::SetValue(this+0x94, fild percent; fmul 0.01f; fstp)
}

void SwgCuiLoadingSpace::setupPage(const std::string &, const StringId &textIdIn, const StringId &titleIdIn, const std::string &pictureIn)
{
    StringId textId = textIdIn;
    StringId titleId = titleIdIn;
    std::string picture = pictureIn;
    if (textId.isInvalid() || titleId.isInvalid() || picture.empty())         // on both ids, then the picture's begin == end
    {
        textId = defaultTextId();
        titleId = defaultTitleId();
        picture = kDefaultPicture;
    }
    m_textScreenshotName->SetText(localized(titleId));                        // +0x8c = the title id's text (a copy of the second id)
    m_text->SetText(localized(textId));                                       // +0x90 = the first id's text
    std::string shot = picture;
    if (!textureExists(shot))
        shot = kDefaultPicture;
    m_screenshot->SetSourceResource(toUi(shot));
}
