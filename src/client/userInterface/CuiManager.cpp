// CuiManager.cpp -- see CuiManager.h.
#include "CuiManager.h"

#include "Audio.h"
#include "ByteStream.h"
#include "ClientEffectMessages.h"
#include "CuiIoWin.h"
#include "CuiLayer.h"
#include "CuiLayerRenderer.h"
#include "CuiManagerManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiSoundCanvas.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "IoWinManager.h"
#include "LoginMessages.h"
#include "Message.h"
#include "Receiver.h"
#include "StringId.h"
#include "UICanvas.h"
#include "UIEffector.h"
#include "UILoader.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRenderState.h"
#include "UITextStyleManager.h"
#include "UnicodeUtils.h"
#include "clientGraphics/Graphics.h"

#include <cstdio>
#include <cstring>
#include <string.h>
#include <vector>

namespace
{
    // the callback of the exit confirmation box (the completed button is Yes (4) or Ok (1))
    void onExitGameMessageBoxClosed(const CuiMessageBox &box)
    {
        if (box.completedAffirmative())
            CuiManager::exitGame(true);
    }

    // the mode callback of the CuiIoWin the tutorial asks for ("changeMouseMode", the string): the next change of the pointer mode is
    // reported to the server with a reliable NewbieTutorialResponse of the same name (ctor, GameNetwork::send)
    const char *const kChangeMouseModeRequest = "changeMouseMode";
    CuiManager::NetworkStatusHooks s_networkStatusHooks;

    void reportMouseModeChanged(void *)
    {
        if (s_networkStatusHooks.sendNewbieTutorialResponse)
            s_networkStatusHooks.sendNewbieTutorialResponse(kChangeMouseModeRequest);
        else
            CuiMediatorHost::reportUnimplemented("CuiManager NetworkStatusManager: NewbieTutorialResponse(changeMouseMode) is not sent (no GameNetwork hook)");
    }

    // CuiManagerNamespace::NetworkStatusManager (RTTI .?AVNetworkStatusManager@?%c:\work\...\clientUserInterface\src\shared\core\CuiManager.cpp1751317421, vtable
    // { deleting destructor, receiveMessage }, 0x10 bytes: the Receiver (+0 vptr, +4 emitter targets, +8 flag) and +0xc the message box it shows).  The
    // constructor connects it to "ErrorMessage" and "NewbieTutorialRequest"; CuiManager::install creates it, CuiManager::remove deletes it.
    class NetworkStatusManager : public MessageDispatch::Receiver
    {
    public:
        NetworkStatusManager() : MessageDispatch::Receiver(), m_messageBox(nullptr)
        {
            connectToMessage("ErrorMessage");
            connectToMessage("NewbieTutorialRequest");
        }
        virtual ~NetworkStatusManager() {}                                                      // the Receiver destructor only, the box stays with the box registry

        virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message)
        {
            (void)source;
            if (message.isType("ErrorMessage"))
            {
                // the previous box of this listener is closed first (its CLOSED message comes back through this function and clears +0xc)
                if (m_messageBox)
                    m_messageBox->closeMessageBox();
                const MessageDispatch::Message<Archive::ByteStream> *const payload = dynamic_cast<const MessageDispatch::Message<Archive::ByteStream> *>(&message);
                if (!payload)
                    return;
                try
                {
                    Archive::ReadIterator ri = payload->getValue().begin();
                    const ErrorMessage error(ri);
                    // "<error name> : <description>" (appends the literal, the second string) as a modal information box
                    const std::string text = error.getErrorName() + " : " + error.getDescription();
                    const UIString wide = UIUnicode::narrowToWide(text);
                    m_messageBox = s_networkStatusHooks.createInfoBox ? s_networkStatusHooks.createInfoBox(wide) : CuiMessageBox::createInfoBox(wide, nullptr, true);
                    if (m_messageBox)
                        m_messageBox->connectToMessages(*this);
                }
                catch (const Archive::ReadException &)
                {
                    // the original lets the unpack exception out of the dispatch; a malformed message is dropped
                }
                return;
            }
            if (message.isType("NewbieTutorialRequest"))
            {
                const MessageDispatch::Message<Archive::ByteStream> *const payload = dynamic_cast<const MessageDispatch::Message<Archive::ByteStream> *>(&message);
                if (payload)
                {
                    try
                    {
                        Archive::ReadIterator ri = payload->getValue().begin();
                        const NewbieTutorialRequest request(ri);
                        if (request.getRequest() == kChangeMouseModeRequest)
                            if (CuiIoWin *const ioWin = s_networkStatusHooks.getIoWin ? s_networkStatusHooks.getIoWin() : CuiManager::getIoWin())
                                ioWin->setModeCallback(&reportMouseModeChanged, this);
                    }
                    catch (const Archive::ReadException &)
                    {
                    }
                }
            }
            // the CLOSED message of this listener's box: the box is gone
            const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            if (boxMessage && boxMessage->getMessageBox() == m_messageBox && message.isType(CuiMessageBox::Messages::CLOSED))
                m_messageBox = nullptr;
        }

        const CuiMessageBox *getMessageBox() const { return m_messageBox; }

    private:
        CuiMessageBox *m_messageBox;                                                            // +0xc
    };
    NetworkStatusManager *s_networkStatus = nullptr;

    // CuiLayer::Loader: the UILoader with the client's own tokens, reading its files through the engine's file system
    class Loader : public UILoader
    {
    public:
        explicit Loader(const CuiManager::FileReader &reader) : mReader(reader) {}
        virtual bool LoadStringFromResource(const UINarrowString &name, UINarrowString &text)
        {
            return mReader ? mReader(name, text) : UILoader::LoadStringFromResource(name, text);
        }
    private:
        CuiManager::FileReader mReader;
    };

    CuiManager::InstallData s_lastInstallData;
    bool s_installed = false;
    bool s_managersInstalled = false;
    CuiLayer::EngineCanvas *s_canvas = nullptr;
    CuiLayer::SoundCanvas *s_soundCanvas = nullptr;
    CuiLayer::TextureCanvasFactory *s_canvasFactory = nullptr;
    CuiLayer::StringFactory *s_stringFactory = nullptr;
    UIPage *s_rootPage = nullptr;
    CuiIoWin *s_ioWin = nullptr;
    bool s_theIoWinClosed = false;
    bool s_resetRequested = false;
    bool s_pointerMotionCapturedByUiX = false;
    bool s_pointerMotionCapturedByUiY = false;
    float s_cameraInertia = 0.0f;
    CuiManager::ImplementationInstallFunction s_installFunction = nullptr;
    CuiManager::ImplementationInstallFunction s_removeFunction = nullptr;
    CuiManager::ImplementationUpdateFunction s_updateFunction = nullptr;
    CuiManager::ImplementationTestFunction s_testFunction = nullptr;
    // the update steps of other packages, by the address of the original function
    const unsigned int kUpdateStepAddresses[] = { 0x9051e0, 0x89a4c0, 0x953a50, 0x9568e0, 0x916290, 0x4ad440 };
    CuiManager::UpdateStepFunction s_updateSteps[6] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
    bool s_updateStepReported[6] = { false, false, false, false, false, false };

    void runUpdateStep(unsigned int address, float elapsedSeconds)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (kUpdateStepAddresses[i] != address)
                continue;
            if (s_updateSteps[i])
                s_updateSteps[i](elapsedSeconds);
            else if (!s_updateStepReported[i])
            {
                s_updateStepReported[i] = true;
                char text[96];
                std::snprintf(text, sizeof(text), "CuiManager::update: manager update 0x%06x (other package)", address);
                CuiMediatorHost::reportUnimplemented(text);
            }
            return;
        }
    }
    bool s_installVerbose = false;                            // flag ClientUserInterface/installVerbose
    bool s_installDebug = false;                              // flag ClientUserInterface/install
    bool s_textDropShadow = true;                             // flag ClientUserInterface/textDropShadow
    CuiLayer::CursorInterface *s_cursorInterface = nullptr;
    SoundId s_musicSoundId;
    const char *const s_musicName = "sound/music_main_title.snd";
}

bool CuiManager::install(const InstallData &data)
{
    if (s_installed)
        return true;
    s_lastInstallData = data;

    // the three debug flags (the progress lines the first two switch on are debug output)
    static bool s_debugFlagsRegistered = false;                  // (install runs again after a reset request: the flags stay registered once)
    if (!s_debugFlagsRegistered)
    {
        s_debugFlagsRegistered = true;
        DebugFlags::registerFlag(s_installVerbose, "ClientUserInterface", "installVerbose");
        DebugFlags::registerFlag(s_installDebug, "ClientUserInterface", "install");
        DebugFlags::registerFlag(s_textDropShadow, "ClientUserInterface", "textDropShadow");
    }

    UIManager &manager = UIManager::gUIManager();
    manager.SetLocale(data.locale);                              // +0xf0 <- shared locale

    CuiLayer::install();
    s_canvas = new CuiLayer::EngineCanvas;                       // constructed from the UICanvas constructor
    manager.SetDrawCursor(false);
    s_soundCanvas = new CuiLayer::SoundCanvas;
    manager.SetSoundCanvas(s_soundCanvas);                       // one UISoundCanvas class for both packages
    manager.SetScriptEngineEnabled(true);                        // install before loading the root UI
    s_cursorInterface = new CuiLayer::CursorInterface;
    manager.SetCursorInterface(s_cursorInterface);

    s_canvasFactory = new CuiLayer::TextureCanvasFactory;
    manager.AddCanvasFactory(s_canvasFactory);

    Loader loader(data.reader);
    UIPage *root = loader.LoadRootPage(data.rootPageFile);
    if (!root)
    {
        std::fprintf(stderr, "CuiManager::install: cannot load the root page %s\n", data.rootPageFile.c_str());
        CuiManager::remove();
        return false;
    }
    // every widget child of the root page is hidden (IsA(TUIWidget 0xb), vtable +0xb4 SetVisible(false)) -- the mediators show their pages when they
    // activate -- and the child named "Console" (UIBaseObject, a case insensitive compare of the name) is moved to the top of the root page (vtable +0x64
    // MoveChild(console, Top))
    {
        UIBaseObject *console = nullptr;
        const UIBaseObject::UIObjectList &children = root->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            UIBaseObject *const child = *i;
            if (child->IsA(TUIWidget))
                static_cast<UIWidget *>(child)->SetVisible(false);
            if (_stricmp(child->GetName().c_str(), "Console") == 0)
                console = child;
        }
        if (console)
            root->MoveChild(console, UIBaseObject::Top);
    }

    UITextStyleManager::GetInstance().LoadFonts(*root, loader);
    root->Link();                                                // vtable +0x68

    s_stringFactory = new CuiLayer::StringFactory;
    manager.AddStringFactory(s_stringFactory);

    // the root page covers the render target (SetSize, vtable +0x78)
    int width = data.width > 0 ? data.width : Graphics::getCurrentRenderTargetWidth();
    int height = data.height > 0 ? data.height : Graphics::getCurrentRenderTargetHeight();
    root->SetSize(UISize(width, height));
    root->ForcePackChildren();                                   // the whole tree is packed for the new size
    manager.SetRootPage(root);                                   // also applies the root's default palette
    s_rootPage = root;

    CuiManagerManager::install(root);
    s_managersInstalled = true;

    root->ResetLocalizedStrings();                               // the "Strings" step: root page vtable +0x38, localizes every text now that the factory exists

    if (data.createIoWin)
    {
        s_ioWin = new CuiIoWin;
        s_theIoWinClosed = false;
        s_ioWin->open();
    }
    s_installed = true;
    if (s_ioWin)
        s_ioWin->setPointerToggledOn(CuiIoWin::services().getMouseModeDefault ? CuiIoWin::services().getMouseModeDefault() : false);
    installNetworkStatusListener();                              // the ErrorMessage -> message box listener
    if (s_installFunction)
        s_installFunction();
    return true;
}

void CuiManager::remove()
{
    // Partial, mirroring the partial install: the original also deletes the objects this install does not create (the Console page
    // among them), clears the UIManager slots, deletes the UIManager singleton itself
    // and finally runs the UI library teardown; the "CuiManager::remove ..." progress lines are printed under a debug flag.
    CuiMediatorHost::reportUnimplemented("CuiManager::remove: teardown of the objects the partial install does not create, UIManager singleton delete");
    if (s_installed || s_managersInstalled || s_canvas)
    {
        if (s_removeFunction)
            s_removeFunction();
        removeNetworkStatusListener();                           // the listener is deleted after the application remove function
        if (s_managersInstalled)
        {
            CuiManagerManager::remove();
            s_managersInstalled = false;
        }
        terminateIoWin();
        delete s_ioWin;
        s_ioWin = nullptr;
    }

    UIManager &manager = UIManager::gUIManager();
    manager.SetScriptEngineEnabled(false);                       // the script engine is off during CuiManager::remove
    manager.SetCursorInterface(nullptr);
    delete s_cursorInterface;
    s_cursorInterface = nullptr;
    manager.SetSoundCanvas(nullptr);
    delete s_soundCanvas;
    s_soundCanvas = nullptr;
    if (s_stringFactory)
    {
        manager.RemoveStringFactory(s_stringFactory);
        delete s_stringFactory;
        s_stringFactory = nullptr;
    }
    if (s_canvasFactory)
    {
        manager.RemoveCanvasFactory(s_canvasFactory);
        delete s_canvasFactory;
        s_canvasFactory = nullptr;
    }
    CuiLayer::remove();
    s_canvas = nullptr;                                          // the canvas is reference counted by its creator in the original; leak-free in tests via Detach
    s_rootPage = nullptr;
    s_installed = false;
}

bool CuiManager::isInstalled()
{
    return s_installed;
}

CuiManager::NetworkStatusHooks &CuiManager::networkStatusHooks()
{
    return s_networkStatusHooks;
}

bool CuiManager::hasNetworkStatusListener()
{
    return s_networkStatus != nullptr;
}

void CuiManager::installNetworkStatusListener()
{
    if (!s_networkStatus)
        s_networkStatus = new NetworkStatusManager;
}

void CuiManager::removeNetworkStatusListener()
{
    delete s_networkStatus;
    s_networkStatus = nullptr;
}

const CuiMessageBox *CuiManager::getNetworkStatusMessageBox()
{
    return s_networkStatus ? s_networkStatus->getMessageBox() : nullptr;
}

UIPage *CuiManager::getRootPage()
{
    return s_rootPage;
}

UICanvas *CuiManager::getEngineCanvas()
{
    return s_canvas;
}

UISoundCanvas *CuiManager::getSoundCanvas()
{
    return s_soundCanvas;
}

void CuiManager::update(float elapsedSeconds, float totalSeconds, int frameNumber)      // the parts that belong to the UI
{
    if (s_resetRequested)                                        // flag
    {
        s_resetRequested = false;
        remove();
        install(s_lastInstallData);                              // the original reads the same configuration again
        return;
    }

    CuiMessageBox::update();
    // the order of the extra update steps: one after the message boxes, one after the canvas use stamp and before the UIManager clock,
    // three between CuiMediator::updateAll and CuiManagerManager::update, and one (a 5 second timer) after the canvas sweep
    runUpdateStep(0x9051e0, elapsedSeconds);
    CuiLayer::TextureCanvas::SetUseStamp(totalSeconds, frameNumber);        // time, Graphics::getFrameNumber
    runUpdateStep(0x89a4c0, elapsedSeconds);
    UIManager &manager = UIManager::gUIManager();
    // its own millisecond clock, 1/60 s ticks with carry.  The original only runs it while the CuiIoWin exists; the
    // CuiIoWin is opt-in here (InstallData::createIoWin), so the clocks run unconditionally.
    manager.Update();
    CuiMediator::updateAll(elapsedSeconds);
    runUpdateStep(0x953a50, elapsedSeconds);
    runUpdateStep(0x9568e0, elapsedSeconds);
    runUpdateStep(0x916290, elapsedSeconds);
    CuiManagerManager::update(elapsedSeconds);

    // texture canvases not used for 10 seconds and 300 frames give their texture back
    std::vector<UICanvas *> canvases;
    manager.GetCanvases(canvases);
    for (size_t i = 0; i < canvases.size(); ++i)
        if (CuiLayer::TextureCanvas *texture = dynamic_cast<CuiLayer::TextureCanvas *>(canvases[i]))
            // the time difference is compared unrounded (x87 intermediate, modelled in double like the rest of the project)
            if (texture->IsLoaded() && 10.0 < static_cast<double>(totalSeconds) - static_cast<double>(texture->GetStampTime()) &&
                frameNumber - texture->GetStampFrame() > 300)
                texture->Unload();

    runUpdateStep(0x4ad440, elapsedSeconds);
    CuiMediator::garbageCollect(false);
    if (s_updateFunction)
        s_updateFunction(elapsedSeconds);
}

namespace
{
    CuiManager::RenderStepFunction s_preRenderStep = nullptr;
    CuiManager::RenderStepFunction s_postRenderStep = nullptr;
}

void CuiManager::setPreRenderStep(RenderStepFunction step) { s_preRenderStep = step; }
void CuiManager::setPostRenderStep(RenderStepFunction step) { s_postRenderStep = step; }
bool CuiManager::getTextDropShadow() { return s_textDropShadow; }

void CuiManager::render()
{
    if (!s_installed || !s_canvas)
        return;
    // the viewport covers the render target (0, 0, width, height, 0, 1)
    Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
    // the UI is drawn solid whatever the fill mode of the world was
    const GlFillMode fillMode = Graphics::getFillMode();
    Graphics::setFillMode(GFM_solid);
    s_canvas->BeginRendering();
    // the canvas-side managers queue their text and bubbles (setPreRenderStep; the game side forces the player's show mesh flag on first)
    // the text drop shadows follow the debug flag while they do
    const bool dropShadows = UIRenderState::GetDropShadowsEnabled();
    UIRenderState::SetDropShadowsEnabled(s_textDropShadow);
    if (s_preRenderStep)
        s_preRenderStep(*s_canvas);
    UIRenderState::SetDropShadowsEnabled(dropShadows);
    UIManager::gUIManager().Render(*s_canvas);
    s_canvas->Flush();                                           // CuiLayerRenderer::flush
    s_canvas->EndRendering();
    Graphics::setFillMode(fillMode);
    if (s_postRenderStep)
        s_postRenderStep(*s_canvas);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiManager::UpdateStepFunction CuiManager::getUpdateStep(unsigned int address)
{
    for (int i = 0; i < 6; ++i)
        if (kUpdateStepAddresses[i] == address)
            return s_updateSteps[i];
    return nullptr;
}

bool CuiManager::setUpdateStep(unsigned int address, UpdateStepFunction step)
{
    for (int i = 0; i < 6; ++i)
        if (kUpdateStepAddresses[i] == address)
        {
            s_updateSteps[i] = step;
            return true;
        }
    return false;
}

void CuiManager::clearUpdateSteps()
{
    for (int i = 0; i < 6; ++i)
    {
        s_updateSteps[i] = nullptr;
        s_updateStepReported[i] = false;
    }
}

void CuiManager::setImplementationInstallFunctions(ImplementationInstallFunction installFunc, ImplementationInstallFunction removeFunc, ImplementationUpdateFunction updateFunc)
{
    s_installFunction = installFunc;
    s_removeFunction = removeFunc;
    s_updateFunction = updateFunc;
}

void CuiManager::setImplementationTestFunction(ImplementationTestFunction testFunc)
{
    s_testFunction = testFunc;
}

CuiIoWin *CuiManager::getIoWin()
{
    return s_ioWin;
}

void CuiManager::raiseToTop()
{
    if (!s_ioWin)
        return;
    if (!s_theIoWinClosed)
        s_ioWin->close();
    else
        s_theIoWinClosed = false;
    s_ioWin->open();
}

void CuiManager::terminateIoWin()
{
    if (s_ioWin && !s_theIoWinClosed)
    {
        s_theIoWinClosed = true;
        s_ioWin->close();
        Audio::stopAllSounds(0.0f);
        Audio::stopSound(s_musicSoundId, 0.0f);
    }
}

bool CuiManager::getPointerInputActive()
{
    if (CuiMessageBox::getModalMessageBoxCount() > 0)
        return true;
    return s_ioWin ? s_ioWin->getPointerInputActive() : false;
}

bool CuiManager::getInputToggleActive()
{
    if (CuiMessageBox::getModalMessageBoxCount() < 1 && s_ioWin)
        return s_ioWin->getInputToggleActive();
    return false;
}

bool CuiManager::getPointerToggledOn()
{
    return s_ioWin && s_ioWin->getPointerToggledCount() > 0;
}

void CuiManager::requestPointer(bool b)
{
    if (s_ioWin)
        s_ioWin->requestPointer(b);
}

void CuiManager::requestKeyboard(bool b)
{
    if (s_ioWin)
        s_ioWin->requestKeyboard(b);
}

bool CuiManager::getPointerMotionCapturedByUiX()
{
    return s_pointerMotionCapturedByUiX;
}

bool CuiManager::getPointerMotionCapturedByUiY()
{
    return s_pointerMotionCapturedByUiY;
}

float CuiManager::getCameraInertia()
{
    return s_cameraInertia;
}

void CuiManager::setCameraInertia(float f)
{
    if (s_cameraInertia != f)
    {
        s_cameraInertia = f;
        if (s_ioWin)
            CuiIoWin::flashDeadZoneInertia();
    }
}

void CuiManager::requestReset()
{
    s_resetRequested = true;
}

bool CuiManager::getLocalizedString(const std::string &name, UIString &dest)
{
    if (name.empty())
        return false;
    const UIString key = UIUnicode::narrowToWide(name);
    if (name[0] == '@')
        return UIManager::gUIManager().LocalizeString(key, dest);
    if (!s_stringFactory)
        return false;
    return s_stringFactory->GetLocalizedString(key, dest);
}

UIString CuiManager::getLocalizedString(const std::string &name)
{
    UIString result;
    getLocalizedString(name, result);
    return result;
}

void CuiManager::exitGame(bool confirmed)
{
    if (confirmed)
    {
        CuiMediatorFactory::deactivateAll();
        terminateIoWin();
        return;
    }
    // CuiMessageBox::createYesNoBox(StringId("ui", "confirm_exit_game").localize, callback, modal) -- the confirmation of the
    // game menu's Exit button and of the character creation's exit; Yes (or Ok) confirms with exitGame(true)
    const Unicode::String prompt = StringId("ui", "confirm_exit_game").localize();
    CuiMessageBox::createYesNoBox(UIString(prompt.begin(), prompt.end()), &onExitGameMessageBoxClosed);
}

void CuiManager::resetLocalizedStrings()
{
    // reload the localization tables, then the root page re-localizes every text (vtable +0x38)
    UIManager::reportUnimplemented("CuiManager::resetLocalizedStrings: LocalizationManager reload");
    if (s_rootPage)
        s_rootPage->ResetLocalizedStrings();
}

void CuiManager::restartMusic(bool onlyIfNotPlaying)
{
    if (onlyIfNotPlaying && Audio::isSoundPlaying(s_musicSoundId))
        return;
    Audio::stopSound(s_musicSoundId, 1.0f);
    s_musicSoundId = Audio::restartSound(s_musicName, nullptr, 0.0f);       // SoundId::operator
}

void CuiManager::stopMusic(float fadeout)
{
    Audio::stopSound(s_musicSoundId, fadeout);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// playUiEffect: the server's UiPlayEffect message (PlayerCreatureController) names a UI effect as text, e.g.
//   "page=SwgCuiHud effect=blink active=true duration=2"
// The text is split at the characters " ," with the characters "=:+" as tokens of their own (Unicode::tokenize).  A value is
// found as follows: the first token that STARTS with the key (a prefix compare, wcsncmp over the key's length) followed by a token that starts with "=" gives the token after it.
// The words come from UIManager's table (the map, filled by from the pointers; looks one up): 0 "active", 1 "=", 2 "cancel"
// 3 "effect", 4 "page", 5 "reset", 6 "ui:".
namespace
{
    enum EffectWord { EW_active, EW_equals, EW_cancel, EW_effect, EW_page, EW_reset, EW_ui };
    const char *const kEffectWords[7] = { "active", "=", "cancel", "effect", "page", "reset", "ui:" };

    typedef std::vector<Unicode::String> TokenVector;

    // wcsncmp(token, key, key.size()) == 0
    bool startsWith(const Unicode::String &token, const Unicode::String &key)
    {
        for (size_t i = 0; i < key.size(); ++i)
            if (i >= token.size() ? key[i] != 0 : token[i] != key[i])
                return false;
        return true;
    }

    bool findEffectValue(const TokenVector &tokens, const Unicode::String &key, Unicode::String &value)
    {
        TokenVector::const_iterator it = tokens.begin();
        for (; it != tokens.end(); ++it)
            if (startsWith(*it, key))
                break;
        if (it == tokens.end() || it + 1 == tokens.end() || it + 2 == tokens.end())
            return false;
        if (!startsWith(*(it + 1), Unicode::narrowToWide(kEffectWords[EW_equals])))
            return false;
        value = *(it + 2);
        return true;
    }

    Unicode::String effectWord(EffectWord word) { return Unicode::narrowToWide(kEffectWords[word]); }

    // the value is "true" for wcsncmp(value, "true", 4) == 0
    bool isTrue(const Unicode::String &value) { return startsWith(value, Unicode::narrowToWide("true")); }

    // Finds the effector the page's CodeData names (a property naming a path from the page, else the page's child of that name).  When there is none, the
    // UI library logs through the Report system (flags 3) and returns null.
    UIBaseObject *findEffector(UIPage &page, const UIBaseObject *codeData, const char *name)
    {
        UIBaseObject *effector = nullptr;
        UINarrowString path;
        if (codeData->GetPropertyNarrow(UILowerString(name), path))
        {
            effector = page.GetObjectFromPath(path.c_str());
            if (!effector)
                FoundationDebug::reportf(3, "Can't find the object from the path\n");
            else if (!effector->IsA(TUIEffector))
            {
                FoundationDebug::reportf(3, "Ids don't match\n");
                effector = nullptr;
            }
        }
        else
            effector = page.GetChild(name);
        if (!effector || !effector->IsA(TUIEffector))
        {
            FoundationDebug::reportf(3, "UIPage [%s] Missing CodeData.\n", page.GetFullPath().c_str());
            return nullptr;
        }
        return effector;
    }
}

void CuiManager::playUiEffect(const std::string &effectText)
{
    TokenVector tokens;
    const Unicode::String delimiters = Unicode::narrowToWide(" ,");
    const Unicode::String separators = Unicode::narrowToWide("=:+");
    Unicode::tokenize(Unicode::narrowToWide(effectText), tokens, &delimiters, &separators);
    if (tokens.empty())
    {
        Warning("playUiEffect - empty effect string.");
        return;
    }

    UIManager &manager = UIManager::gUIManager();
    UIPage *target = manager.GetRootPage();                      // UIManager +4
    Unicode::String value;
    if (findEffectValue(tokens, effectWord(EW_page), value))
    {
        const std::string mediatorName = Unicode::wideToNarrow(value);
        if (CuiMediator *const mediator = CuiMediatorFactory::get(mediatorName.c_str(), false))
            target = &mediator->getPage();                       // +0x10
        else
            Warning("playUiEffect - Mediator (%s) not found.", mediatorName.c_str());
    }
    if (!target)
        return;

    bool reset = false;
    if (findEffectValue(tokens, effectWord(EW_reset), value))
        reset = isTrue(value);
    bool cancel = false;
    if (findEffectValue(tokens, effectWord(EW_cancel), value))
        cancel = isTrue(value);
    if (findEffectValue(tokens, effectWord(EW_active), value))
        target->SetVisible(isTrue(value));                       // vtable +0xb4

    if (reset)
    {
        manager.CancelEffectorsFor(target, true, TUIEffector);
        return;
    }
    if (!findEffectValue(tokens, effectWord(EW_effect), value))
        return;
    UIBaseObject *effector = nullptr;
    const std::string effectName = Unicode::wideToNarrow(value);
    if (!target->GetCodeData())
        FoundationDebug::reportf(3, "UIPage [%s] Missing CodeData pointer.\n", target->GetFullPath().c_str());
    else
        effector = findEffector(*target, target->GetCodeData(), effectName.c_str());
    if (!effector)
        return;
    if (cancel)
    {
        manager.CancelEffector(static_cast<UIEffector *>(effector), target);
        return;
    }
    // every property of the effector that the text names (name=value) is set before it runs
    UIBaseObject::UIPropertyNameVector names;
    effector->GetPropertyNames(names, false);                    // vtable +0x18
    for (size_t i = 0; i < names.size(); ++i)
        if (findEffectValue(tokens, Unicode::narrowToWide(names[i].c_str()), value))
            effector->SetProperty(names[i], UIString(value.begin(), value.end()));      // vtable +0x2c
    target->ExecuteEffector(*static_cast<UIEffector *>(effector));                       // UIManager::ExecuteEffector with the duplicate check on
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiManager::InputManager::updatePointerInputActive()
{
    if (!s_ioWin)
        return;
    bool active = true;
    if (CuiMediator::getCountPointerInputActive() < 1 && s_ioWin->getPointerToggledCount() < 1)
        active = CuiIoWin::services().getUseModelessInterface ? CuiIoWin::services().getUseModelessInterface() : false;
    s_ioWin->setPointerInputActive(active);
    UIManager::gUIManager().SetDrawCursor(s_ioWin->getPointerInputActive());
}

void CuiManager::InputManager::updateKeyboardInputActive()
{
    if (s_ioWin)
        s_ioWin->setKeyboardInputActive(CuiMediator::getCountKeyboardInputActive() > 0);
}

void CuiManager::InputManager::updateInputToggleActive()
{
    if (s_ioWin)
        s_ioWin->setInputToggleActive(CuiMediator::getCountInputToggleActive() > 0);
}

void CuiManager::InputManager::setPointerMotionCapturedByUiX(bool b)
{
    s_pointerMotionCapturedByUiX = b;
}

void CuiManager::InputManager::setPointerMotionCapturedByUiY(bool b)
{
    s_pointerMotionCapturedByUiY = b;
}
