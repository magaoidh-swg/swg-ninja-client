// SwgCuiLoadingGround.cpp -- see SwgCuiLoadingGround.h.
#include "SwgCuiLoadingGround.h"

#include "CuiLoadingManager.h"
#include "Random.h"
#include "Unicode.h"
#include "Message.h"
#include "StringId.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIClockNotifier.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    bool s_loadingGroundShowing = false;
    bool s_genericLoadingData = false;

    // UIText::Clear
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

// the flags are statics of CuiLoadingManager (userInterface) so that GroundScene, which cannot link this library, publishes them; the Stage values are the same
// order as CuiLoadingManager::LoadStage
void CuiLoadingStages::set(Stage stage, bool value) { CuiLoadingManager::setLoadStage(static_cast<CuiLoadingManager::LoadStage>(stage), value); }
bool CuiLoadingStages::get(Stage stage) { return CuiLoadingManager::getLoadStage(static_cast<CuiLoadingManager::LoadStage>(stage)); }
void CuiLoadingStages::setLoadingGroundShowing(bool b) { s_loadingGroundShowing = b; }
bool CuiLoadingStages::isLoadingGroundShowing() { return s_loadingGroundShowing; }
void CuiLoadingStages::setGenericLoadingData(bool b) { s_genericLoadingData = b; }
bool CuiLoadingStages::isGenericLoadingData() { return s_genericLoadingData; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiLoadingGround::SwgCuiLoadingGround(UIPage &page)
: CuiMediator("SwgCuiLoadingGround", page),
  UIEventCallback(),
  m_clockListener(*this),
  m_receiver(*this, &SwgCuiLoadingGround::receiveMessage),
  m_progressBar(nullptr),
  m_textDesc(nullptr),
  m_textPlanet(nullptr),
  m_screenshotName(nullptr),
  m_percentScroll(nullptr),
  m_flagImage(nullptr),
  m_planetImage(nullptr),
  m_genericRight(nullptr),
  m_screenshot(nullptr),
  m_bouncePosition(0),
  m_bouncing(false),
  m_bounceUp(true),
  m_buttonPrev(nullptr),
  m_textProgress(nullptr)
{
    for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
        m_checks[i] = nullptr;
    getCodeDataObject(TUIWidget, m_progressBar, "progressbar", false);
    getCodeDataObject(TUIText, m_textDesc, "textdesc", false);
    getCodeDataObject(TUIText, m_textPlanet, "textplanet", false);
    getCodeDataObject(TUIImage, m_flagImage, "flagImage", false);
    getCodeDataObject(TUIImage, m_planetImage, "planetImage", false);
    getCodeDataObject(TUIImage, m_genericRight, "genericRight", false);
    getCodeDataObject(TUIImage, m_screenshot, "screenshot", false);
    getCodeDataObject(TUIText, m_screenshotName, "screenshotname", false);
    getCodeDataObject(TUIText, m_percentScroll, "percentscroll", false);
    getCodeDataObject(TUIText, m_textProgress, "textProgress", false);
    getCodeDataObject(TUIButton, m_buttonPrev, "buttonPrev", false);
    getCodeDataObject(TUICheckbox, m_checks[CuiLoadingStages::ServerObjects], "checkserverobjects", false);
    getCodeDataObject(TUICheckbox, m_checks[CuiLoadingStages::FileCaching], "checkfilecaching", false);
    getCodeDataObject(TUICheckbox, m_checks[CuiLoadingStages::WorldLoaded], "checkworldloaded", false);
    getCodeDataObject(TUICheckbox, m_checks[CuiLoadingStages::TerrainGenerated], "checkterraingenerated", false);
    getCodeDataObject(TUICheckbox, m_checks[CuiLoadingStages::PlayerReady], "checkplayerready", false);
    if (!SwgCuiLoginConfig::get().displayLoadingBoxes)
        for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
            m_checks[i]->SetVisible(false);
    m_progressBar->SetVisible(true);
    m_percentScroll->SetVisible(false);
    clearText(*m_textDesc);
    clearText(*m_textPlanet);
    clearText(*m_screenshotName);
    clearText(*m_percentScroll);
    clearText(*m_textProgress);
    registerMediatorObject(*m_buttonPrev, true);
    resetStages();
}

SwgCuiLoadingGround::~SwgCuiLoadingGround()
{
    m_progressBar = nullptr;
    m_textDesc = nullptr;
    m_textPlanet = nullptr;
    m_screenshotName = nullptr;
    m_percentScroll = nullptr;
    m_flagImage = nullptr;
    m_planetImage = nullptr;
    m_genericRight = nullptr;
    m_screenshot = nullptr;
    m_textProgress = nullptr;
    m_buttonPrev = nullptr;
    for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
        m_checks[i] = nullptr;
    m_receiver.disconnectAll();
    UIClockNotifier::server().StopListening(&m_clockListener);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoadingGround::performActivate()
{
    setKeyboardInputActive(true);
    updateProgress();
    if (host().renderUiOnce)
        host().renderUiOnce();
    UIClockNotifier::server().ListenPerFrame(&m_clockListener);
    if (host().setCharacterSelectedFlag)
        host().setCharacterSelectedFlag(true);
    m_receiver.connectToMessage(CuiLoadingManager::Messages::FullscreenBackButtonEnabled);
    resetStages();
    CuiLoadingStages::setLoadingGroundShowing(true);
}

void SwgCuiLoadingGround::performDeactivate()
{
    setKeyboardInputActive(false);
    UIClockNotifier::server().StopListening(&m_clockListener);
    m_receiver.disconnectFromMessage(CuiLoadingManager::Messages::FullscreenBackButtonEnabled);
    resetStages();
    CuiLoadingStages::setLoadingGroundShowing(false);
}

void SwgCuiLoadingGround::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    // the original only computes the message type CRC of the back button message and does nothing with it
    (void)message.isType(CuiLoadingManager::Messages::FullscreenBackButtonEnabled);
}

void SwgCuiLoadingGround::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonPrev)
        return;
    deactivate();
    if (host().setCharacterSelectedFlag)
        host().setCharacterSelectedFlag(false);
    if (host().disconnectConnectionServer)
        host().disconnectConnectionServer();
    CuiLoadingManager::setFullscreenLoadingEnabled(false);
    if (host().hasScene && host().hasScene() && host().quitScene)
        host().quitScene();                                                      // (*scene)->vtable[3]() on the current scene
}

void SwgCuiLoadingGround::ClockListener::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    m_owner.tick();
}

void SwgCuiLoadingGround::tick()                                                 // the body of the clock notification
{
    if (m_textProgress)
    {
        const Unicode::String &loading = CuiLoadingManager::getFullscreenLoadingString();
        // as in the original, the loading string is compared with the text of the member at +0x9c ("textdesc") while the text of +0xc8 ("textProgress") is replaced
        const UIString current = UIString(loading.begin(), loading.end());
        if (!m_textDesc || m_textDesc->GetText() != current)
            m_textProgress->SetText(current);
    }
    updateProgress();
}

namespace
{
    std::string localTexture(const std::string &name)       // the resource the existence test names: "texture/<name>.dds"
    {
        return "texture/" + name + ".dds";
    }

    bool resourceExists(const std::string &name)           // TreeFile::exists (assumed to exist without a file system hook)
    {
        const SwgCuiLoginHost::Services &services = SwgCuiLoginHost::services();
        return services.isTerrainFileValid ? services.isTerrainFileValid(localTexture(name)) : true;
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
}

void SwgCuiLoadingGround::setLoadingInfo(const std::string &planetIn, const StringId &titleIn, const StringId &descriptionIn, const std::string &screenshotIn)
{
    std::string planet = planetIn;
    StringId title = titleIn;
    StringId description = descriptionIn;
    std::string screenshot = screenshotIn;
    const bool genericData = CuiLoadingStages::isGenericLoadingData();
    // a row without a title, a caption or a screenshot is replaced by the generic one (defaults)
    if (title.isInvalid() || description.isInvalid() || screenshot.empty())
    {
        planet = "general";
        title = StringId("loading/tips", "city_map");
        description = StringId("loading/tips_n", "city_map");
        screenshot = "loading/generic/generic_overheadmap";
    }

    // the "general" test reads the planet argument (esi = [ebp+8]), not the copy the fallback above replaced; a planet row without
    // a screenshot therefore takes this branch with the fallback planet name
    if (!genericData && planetIn != "general")
    {
        // the planet's own pictures: flag "loading/<planet>/ui_load_<planet>_flag", planet "loading/<planet>/ui_load_<planet>"; missing ones fall back to the generic flag
        // and the tatooine picture
        m_genericRight->SetVisible(false);
        std::string flag = "loading/" + planet + "/ui_load_" + planet + "_flag";
        if (!resourceExists(flag))
            flag = "loading/generic/ui_load_generic_flag";
        m_flagImage->SetSourceResource(toUi(flag));
        std::string planetImage = "loading/" + planet + "/ui_load_" + planet;
        if (!resourceExists(planetImage))
            planetImage = "loading/tatooine/ui_load_tatooine";
        m_planetImage->SetSourceResource(toUi(planetImage));
    }
    else
    {
        m_flagImage->SetSourceResource(toUi("loading/generic/ui_load_generic_flag"));
        m_genericRight->SetVisible(true);
        m_genericRight->SetSourceResource(toUi((Random::random() & 1) == 0 ? "loading/generic/generic_imperial" : "loading/generic/generic_rebel"));
    }

    // the planet name ("planet_n" table), or "Loading..." without a planet
    UIString planetText;
    if (!planet.empty() && planet != "general")
        planetText = localized(StringId("planet_n", planet));
    else
        planetText = UIString(u"Loading...");
    m_textPlanet->SetText(planetText);

    std::string shot = screenshot;
    if (!resourceExists(shot))
        shot = "loading/tatooine/creatures/tatooine_jawa";
    m_screenshot->SetSourceResource(toUi(shot));

    m_textDesc->SetText(localized(title));
    m_screenshotName->SetText(localized(description));
}

void SwgCuiLoadingGround::updateProgress()
{
    if (m_progressBar)
    {
        UIBaseObject *parent = m_progressBar->GetParent();                       // the nearest widget ancestor
        while (parent && !parent->IsA(TUIWidget))
            parent = parent->GetParent();
        if (!parent)
            return;
        const int width = static_cast<UIWidget *>(parent)->GetSize().x;         // +0x34
        const int percent = CuiLoadingManager::getFullscreenLoadingPercent();
        if (percent < 0)
        {
            // unknown percentage: a short bar bounces from side to side
            if (!m_bouncing)
                m_bouncePosition = 0;
            m_bouncing = true;
            if (m_bouncePosition < 0x31)
            {
                if (m_bouncePosition < 1)
                    m_bounceUp = true;
            }
            else
                m_bounceUp = false;
            m_bouncePosition += m_bounceUp ? 1 : -1;
            m_progressBar->SetLocation(((width - 0x10) * m_bouncePosition) / 0x30, 0, false);
            m_progressBar->SetWidth(8);                                          // vtable +0x7c
        }
        else
        {
            m_bouncing = false;
            m_progressBar->SetWidth((percent * width) / 100);
            m_progressBar->SetLocation(UIPoint(0, 0), false);
        }
    }
    // the load-stage check boxes follow the stage flags
    static const CuiLoadingStages::Stage order[CuiLoadingStages::NumStages] = {CuiLoadingStages::ServerObjects, CuiLoadingStages::FileCaching,
                                                                                CuiLoadingStages::WorldLoaded, CuiLoadingStages::TerrainGenerated,
                                                                                CuiLoadingStages::PlayerReady};        // +0xcc .. +0xdc
    for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
        if (m_checks[order[i]])
            m_checks[order[i]]->SetChecked(CuiLoadingStages::get(order[i]), true);
}

void SwgCuiLoadingGround::resetStages()
{
    for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
        CuiLoadingStages::set(static_cast<CuiLoadingStages::Stage>(i), false);
    for (int i = 0; i < CuiLoadingStages::NumStages; ++i)
        if (m_checks[i])
            m_checks[i]->SetChecked(false, true);
}
