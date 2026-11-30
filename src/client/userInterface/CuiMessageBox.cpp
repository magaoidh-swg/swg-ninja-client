// CuiMessageBox.cpp -- see CuiMessageBox.h.
#include "CuiMessageBox.h"

#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiSoundManager.h"
#include "Emitter.h"
#include "Receiver.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRunner.h"
#include "UIScrollbar.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <algorithm>

namespace
{
    std::vector<CuiMessageBox *> *s_boxes = nullptr;
    bool s_installed = false;
    bool s_boxesDirty = false;                           // a box was created: the next update releases the mouse lock and focuses the top box
    unsigned s_boxCount = 0;                             // the suffix that makes the page names unique
    CuiMessageBox::DefaultButtonTest s_defaultButtonTest = nullptr;
    StringId s_buttonLabels[CuiMessageBox::GBT_Max];     // the label of each button type
    const char *const s_buttonNames[CuiMessageBox::GBT_Max] = { "None", "OkButton", "CancelButton", "NoButton", "YesButton", "AbortButton", "" };

    const UILowerString s_buttonTypeProperty("BUTTON_TYPE");

    void clearPackProperties(UIWidget *widget)       // PackLocation / PackSize set to the empty string
    {
        if (!widget)
            return;
        widget->SetProperty(UIWidget::PropertyName::PackLocation, UIString());
        widget->SetProperty(UIWidget::PropertyName::PackSize, UIString());
    }

    template <typename T> T *find(UIBaseObject *parent, const char *path, UITypeID type)     // GetObjectFromPath(path, type) cast
    {
        return parent ? dynamic_cast<T *>(parent->GetObjectFromPath(path, type)) : nullptr;
    }
}

const char *const CuiMessageBox::Messages::CLOSED = "CuiMessageBox::Messages::cLOSED";               // the lower case c is in the executable
const char *const CuiMessageBox::Messages::COMPLETED = "CuiMessageBox::Messages::COMPLETED";
const char *const CuiMessageBox::Messages::PROGRESS_FINISHED = "CuiMessageBox::Messages::PROGRESS_FINISHED";

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiMessageBox::BoxMessage::BoxMessage(CuiMessageBox *box, const char *type)
    : MessageDispatch::MessageBase(type), m_box(box)
{
}

CuiMessageBox::BoxMessage::~BoxMessage()
{
    m_box = nullptr;
}

CuiMessageBox::ButtonInfo::ButtonInfo(GenericButtonType buttonType, bool defaultButton, bool cancelButton)
    : labelText(), name(), isDefault(defaultButton), isCancel(cancelButton), type(buttonType)
{
    if (buttonType >= GBT_None && buttonType < GBT_Max)
    {
        s_buttonLabels[buttonType].localize(labelText);
        name = s_buttonNames[buttonType];
    }
}

CuiMessageBox::ButtonInfo::ButtonInfo() : labelText(), name(), isDefault(false), isCancel(false), type(GBT_None) {}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMessageBox::install()
{
    s_boxes = new std::vector<CuiMessageBox *>;
    s_buttonLabels[GBT_None] = StringId();
    s_buttonLabels[GBT_Ok] = StringId("ui", "ok");
    s_buttonLabels[GBT_Cancel] = StringId("ui", "cancel");
    s_buttonLabels[GBT_No] = StringId("ui", "no");
    s_buttonLabels[GBT_Yes] = StringId("ui", "yes");
    s_buttonLabels[GBT_Abort] = StringId("ui", "abort");
    s_installed = true;
}

void CuiMessageBox::remove()
{
    if (s_boxes)
    {
        for (std::vector<CuiMessageBox *>::iterator it = s_boxes->begin(); it != s_boxes->end(); ++it)
            if (*it)
                delete *it;                                                   // vtable +0x7c (deleting destructor)
        delete s_boxes;
        s_boxes = nullptr;
    }
    s_installed = false;
}

CuiMessageBox *CuiMessageBox::registerBox(CuiMessageBox *box)                 // the push_back
{
    if (s_boxes)
        s_boxes->push_back(box);
    s_boxesDirty = true;
    return box;
}

void CuiMessageBox::update()
{
    if (!s_boxes || s_boxes->empty())
        return;

    bool changed = false;
    CuiMessageBox *lastLive = nullptr;
    for (std::vector<CuiMessageBox *>::iterator it = s_boxes->begin(); it != s_boxes->end(); ++it)
    {
        CuiMessageBox *const box = *it;
        if (!box)
            changed = true;
        else if (box->m_killme)
        {
            changed = true;
            delete box;
            *it = nullptr;
        }
        else
            lastLive = box;
    }

    if (!changed && !s_boxesDirty)
    {
        s_boxesDirty = false;
        return;
    }

    if (lastLive)
    {
        if (UIPage *const root = UIManager::gUIManager().GetRootPage())
            root->ReleaseMouseLock(UIPoint(0, 0));
        if (lastLive->m_innerPage)
            lastLive->m_innerPage->SetFocus();
    }
    if (changed)
        s_boxes->erase(std::remove(s_boxes->begin(), s_boxes->end(), static_cast<CuiMessageBox *>(nullptr)), s_boxes->end());
    s_boxesDirty = false;
}

int CuiMessageBox::getModalMessageBoxCount()
{
    return s_boxes ? static_cast<int>(s_boxes->size()) : 0;
}

void CuiMessageBox::setDefaultButtonTest(DefaultButtonTest test)
{
    s_defaultButtonTest = test;
}

void CuiMessageBox::ensureFocus()
{
    if (!s_boxes || s_boxes->empty())
        return;
    CuiMessageBox *const box = s_boxes->back();
    if (!box)
        return;

    if (box->m_innerPage)
        box->m_innerPage->SetFocus();
    if (box->m_closeButton)
        box->m_closeButton->SetFocus();
    for (std::vector<UIWidget *>::const_iterator it = box->m_buttons.begin(); it != box->m_buttons.end(); ++it)
    {
        bool isDefault = false;
        if (s_defaultButtonTest)
            isDefault = s_defaultButtonTest(**it);
        else if (const UIButton *const button = dynamic_cast<const UIButton *>(*it))
            isDefault = button->IsDefaultButton();
        if (isDefault)
            (*it)->SetFocus();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiMessageBox::CuiMessageBox(bool modal, CallbackFunc callbackFunc)
    : m_killme(false), m_modal(modal), m_mainPage(nullptr), m_innerPage(nullptr), m_text(nullptr), m_scrollbar(nullptr), m_sampleButton(nullptr), m_buttons(),
      m_transitionTarget(nullptr), m_emitter(new MessageDispatch::Emitter), m_completedButtonType(GBT_None), m_transceiverClosed(nullptr), m_closeButton(nullptr),
      m_callbackFunc(callbackFunc), m_runner(nullptr), m_composite(nullptr), m_compositeButtons(nullptr), m_compositeMargins(0, 0, 0, 0)
{
    UIManager &ui = UIManager::gUIManager();
    UIPage *const root = ui.GetRootPage();
    if (root)
    {
        root->ReleaseMouseLock(UIPoint(0, 0));
        UIPage *const templatePage = find<UIPage>(root, "/MsgBox", TUIPage);
        UIPage *const templateInner = find<UIPage>(templatePage, "InnerPage", TUIPage);
        if (templatePage && templateInner)
        {
            m_mainPage = dynamic_cast<UIPage *>(templatePage->Clone());       // vtable +8
            m_mainPage->CopyPropertiesFrom(*templatePage);                    // vtable +0x3c
            m_mainPage->SetName(m_mainPage->GetName() + "_" + std::to_string(s_boxCount++));     // every box page has its own name
            m_innerPage = dynamic_cast<UIPage *>(templateInner->DuplicateObject());           // vtable +0x6c
            m_mainPage->AddChild(m_innerPage);

            m_composite = find<UIComposite>(m_innerPage, "comp", TUIComposite);
            m_compositeButtons = find<UIComposite>(m_composite, "cButtons", TUIComposite);
            m_sampleButton = find<UIButton>(m_compositeButtons, "b", TUIButton);
            m_text = find<UIText>(m_composite, "pText.text", TUIText);
            m_scrollbar = find<UIScrollbar>(m_composite, "pText.scroll", TUIScrollbar);
            m_closeButton = find<UIButton>(m_innerPage, "bg.mmc.close", TUIButton);
            m_runner = dynamic_cast<UIRunner *>(m_composite ? m_composite->GetObjectFromPath("runner", TUIRunner) : nullptr);
            if (!m_composite || !m_compositeButtons || !m_sampleButton || !m_text || !m_scrollbar || !m_closeButton)
            {
                CuiMediatorHost::reportUnimplemented("CuiMessageBox::CuiMessageBox: the /MsgBox page lacks one of comp / cButtons / b / pText.text / pText.scroll / bg.mmc.close");
                m_text = nullptr;
            }
            else
            {
                m_sampleButton->SetVisible(false);
                m_sampleButton->Attach(nullptr);                              // the sample is kept alive when the buttons are cleared
                m_compositeButtons->Clear();
                m_compositeButtons->SetVisible(false);
                m_closeButton->AddCallback(this);
                if (m_runner)
                    m_runner->SetVisible(false);
                else
                    CuiMediatorHost::reportUnimplemented("CuiMessageBox: the \"runner\" widget is missing from the message box");

                clearPackProperties(m_composite);
                clearPackProperties(m_compositeButtons);
                clearPackProperties(m_text->GetParentWidget());
                clearPackProperties(m_text);

                root->AddChild(m_mainPage);
                root->MoveChild(m_mainPage, UIBaseObject::Top);
                m_mainPage->Link();
                m_mainPage->SetEnabled(true);
                m_mainPage->SetVisible(true);
                m_innerPage->SetFocus();
                m_closeButton->SetFocus();
            }
        }
        else
            CuiMediatorHost::reportUnimplemented("CuiMessageBox::CuiMessageBox: no /MsgBox page in the UI tree");
    }

    CuiMediator::incrementPointerInputActiveCount(1);
    CuiMediator::incrementKeyboardInputActiveCount(1);

    if (m_text)
    {
        const UIRect rect = m_composite->GetRect();
        m_compositeMargins = UIRect(rect.left, rect.top, m_innerPage->GetWidth() - rect.right, m_innerPage->GetHeight() - rect.bottom);
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->resetInputMaps();                                          // the box owns the whole input
    }
}

CuiMessageBox::~CuiMessageBox()
{
    if (m_sampleButton)
        m_sampleButton->Detach(nullptr);
    m_sampleButton = nullptr;
    CuiMediator::incrementPointerInputActiveCount(-1);
    CuiMediator::incrementKeyboardInputActiveCount(-1);
    closeMessageBox();                                                        // a no-op when the page is already hidden
    m_innerPage = nullptr;
    if (m_mainPage && m_mainPage->GetParent())
        m_mainPage->GetParent()->RemoveChild(m_mainPage);                     // vtable +0x44
    m_mainPage = nullptr;
    m_text = nullptr;
    m_scrollbar = nullptr;
    delete m_emitter;
    m_emitter = nullptr;
    delete m_transceiverClosed;
    m_transceiverClosed = nullptr;
    m_callbackFunc = nullptr;
}

void CuiMessageBox::setWidgets(UIPage *mainPage, UIWidget *innerPage, UIWidget *closeButton)
{
    m_mainPage = mainPage;
    m_innerPage = dynamic_cast<UIPage *>(innerPage);
    m_closeButton = closeButton;
}

void CuiMessageBox::addButtonWidget(UIWidget *button)
{
    m_buttons.push_back(button);
}

void CuiMessageBox::setModal(bool b)
{
    m_modal = b;
    layout();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMessageBox::setText(const UIString &text, bool doLayout)
{
    if (!m_text)
        return;
    m_text->SetText(text);
    m_text->SetEnabled(true);
    m_text->SetVisible(true);
    if (doLayout)
        layout();
}

void CuiMessageBox::addButton(const ButtonInfo &info, bool doLayout)
{
    if (!m_text)
        return;
    UIButton *const button = dynamic_cast<UIButton *>(m_sampleButton->DuplicateObject());
    UIString typeString;
    if (UIUtils::FormatInteger(typeString, static_cast<int>(info.type)))
        button->SetProperty(s_buttonTypeProperty, typeString);
    m_buttons.push_back(button);
    m_compositeButtons->AddChild(button);
    m_compositeButtons->MoveChild(button, UIBaseObject::Top);
    m_compositeButtons->SetVisible(true);
    button->Link();
    button->SetVisible(true);
    button->SetEnabled(true);
    button->SetIsDefaultButton(info.isDefault);
    button->SetIsCancelButton(info.isCancel);
    button->SetText(info.labelText);
    if (info.isDefault)
        button->SetFocus();
    if (info.isCancel)
        m_completedButtonType = info.type;
    button->SetName(info.name);
    button->AddCallback(this);
    m_closeButton->SetVisible(false);
    if (doLayout)
        layout();
}

void CuiMessageBox::addButton(GenericButtonType type, bool isDefault, bool isCancel, bool doLayout)
{
    if (type == GBT_Max || type == GBT_None)
        return;
    addButton(ButtonInfo(type, isDefault, isCancel), doLayout);
}

void CuiMessageBox::setButtons(const ButtonInfo *buttons, int numButtons, bool doLayout)
{
    for (size_t i = 0; i < m_buttons.size(); ++i)
        if (m_buttons[i] && m_buttons[i]->GetParent() == m_innerPage)
        {
            m_buttons[i]->RemoveCallback(this);
            if (m_compositeButtons)
                m_compositeButtons->RemoveChild(m_buttons[i]);
            m_buttons[i] = nullptr;
        }
    m_buttons.clear();
    for (int i = 0; i < numButtons; ++i)
        addButton(buttons[i], false);
    if (doLayout)
        layout();
}

void CuiMessageBox::setProgressbar(bool b)
{
    // the pointer at +0x1c is never set by the original constructor either (no UIProgressbar is looked up in the "/MsgBox" page, and UIProgressbar itself is
    // a real widget since): the original would write through null, so the call is reported and ignored
    CuiMediatorHost::reportUnimplemented("CuiMessageBox::setProgressbar: the box has no progress bar widget (the original constructor never looks one up)");
    (void)b;
    layout();
}

void CuiMessageBox::setRunner(bool b, bool doLayout)
{
    if (m_runner)
    {
        m_runner->SetVisible(b);
        UIRunner *runner = static_cast<UIRunner *>(m_runner);
        if (b) { runner->ToggleAll(false); runner->SetProgress(0); }
        runner->SetPaused(!b);
    }
    else if (b)
        CuiMediatorHost::reportUnimplemented("CuiMessageBox::setRunner: no UIRunner widget");
    if (doLayout)
        layout();
}

// the buttons get their desired widths, the text is sized to its content (at most a third of the screen), and the pages are packed to fit
void CuiMessageBox::layout()
{
    if (!m_text)
        return;
    long widthRequired = 0;
    if (m_runner && m_runner->HasAttribute(UIWidget::BF_Visible))
        widthRequired = m_runner->GetWidth();

    for (size_t i = 0; i < m_buttons.size(); ++i)
    {
        UIButton *const button = dynamic_cast<UIButton *>(m_buttons[i]);
        if (!button)
            continue;
        UISize desired(0, 0);
        button->GetDesiredSize(desired);
        button->SetWidth(desired.x);
    }
    m_compositeButtons->SetWidth(0);
    m_compositeButtons->Pack();
    UISize extent(0, 0);
    m_compositeButtons->GetScrollExtent(extent);
    m_compositeButtons->SetWidth(extent.x);
    m_compositeButtons->SetLocation(UIPoint(0, 0), false);
    widthRequired = std::max<long>(widthRequired, m_compositeButtons->GetWidth());

    if (!m_text->GetLocalText().empty())
    {
        const long scrollbarWidth = m_scrollbar->GetWidth();
        m_text->SizeToContent();
        const long maxTextWidth = m_mainPage->GetWidth() / 3;
        const long maxTextHeight = m_mainPage->GetHeight() / 3;
        if (maxTextWidth < m_text->GetWidth())
            m_text->SetWidth(maxTextWidth);
        else if (m_text->GetWidth() + scrollbarWidth < widthRequired)
            m_text->SetWidth(widthRequired - scrollbarWidth);
        UISize textExtent(0, 0);
        m_text->GetScrollExtent(textExtent);
        m_text->SetHeight(std::min<long>(textExtent.y, maxTextHeight));
        if (UIPage *const textParent = dynamic_cast<UIPage *>(m_text->GetParent()))
        {
            textParent->SetSize(UISize(m_text->GetWidth() + scrollbarWidth, m_text->GetHeight()));
            m_composite->SetWidth(textParent->GetWidth());
            textParent->SetLocation(UIPoint(0, 0), false);
        }
        widthRequired = std::max<long>(widthRequired, m_composite->GetWidth());
    }

    m_compositeButtons->SetWidth(widthRequired);
    m_composite->SetWidth(widthRequired);
    m_composite->SetHeight(0);
    m_composite->Pack();
    UISize compositeExtent(0, 0);
    m_composite->GetScrollExtent(compositeExtent);
    m_composite->SetHeight(compositeExtent.y);
    m_innerPage->SetWidth(m_compositeMargins.right + m_composite->GetWidth() + m_compositeMargins.left);
    m_innerPage->SetHeight(m_compositeMargins.bottom + m_compositeMargins.top + m_composite->GetHeight());
    m_composite->Center();
    m_composite->SetEnabled(false);                                           // triggers the ui scripts of the composite
    m_composite->SetEnabled(true);
    m_innerPage->Center();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMessageBox::OnButtonPressed(UIWidget *context)
{
    if (context == m_closeButton)
        m_completedButtonType = GBT_Close;
    else
    {
        long type = GBT_None;
        if (context)
            context->GetPropertyLong(s_buttonTypeProperty, type);
        m_completedButtonType = static_cast<GenericButtonType>(type);
    }
    m_emitter->emitMessage(CompletedMessage(this, m_completedButtonType));
    closeMessageBox();
}

void CuiMessageBox::closeMessageBox()
{
    if (!m_mainPage || !m_mainPage->HasAttribute(UIWidget::BF_Visible))
        return;
    m_mainPage->SetVisible(false);
    m_mainPage->SetEnabled(false);
    m_killme = true;
    m_emitter->emitMessage(BoxMessage(this, Messages::CLOSED));
    if (m_transceiverClosed)
        m_transceiverClosed->emitMessage(*this);
    if (m_callbackFunc)
        m_callbackFunc(*this);
    if (m_transitionTarget)
        CuiMediatorFactory::activate(m_transitionTarget, nullptr, true);
}

void CuiMessageBox::connectToMessages(MessageDispatch::Receiver &receiver) const
{
    receiver.connectToEmitter(*m_emitter, Messages::COMPLETED);
    receiver.connectToEmitter(*m_emitter, Messages::CLOSED);
    receiver.connectToEmitter(*m_emitter, Messages::PROGRESS_FINISHED);
}

void CuiMessageBox::disconnectFromMessages(MessageDispatch::Receiver &receiver) const
{
    receiver.disconnectFromEmitter(*m_emitter, Messages::COMPLETED);
    receiver.disconnectFromEmitter(*m_emitter, Messages::CLOSED);
    receiver.disconnectFromEmitter(*m_emitter, Messages::PROGRESS_FINISHED);
}

CuiMessageBox::ClosedTransceiver &CuiMessageBox::getTransceiverClosed()
{
    if (!m_transceiverClosed)
        m_transceiverClosed = new ClosedTransceiver;
    return *m_transceiverClosed;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiMessageBox *CuiMessageBox::createMessageBox(CallbackFunc callbackFunc, bool modal, bool runner, bool doLayout)
{
    if (!s_boxes)
        return nullptr;
    CuiMessageBox *const box = new CuiMessageBox(modal, callbackFunc);
    if (!box->hasWidgets())
    {
        delete box;                                                           // a build without the "/MsgBox" page has no boxes
        return nullptr;
    }
    UIManager &ui = UIManager::gUIManager();
    ui.AbortDragAndDrop(nullptr);
    s_boxes->push_back(box);
    s_boxesDirty = true;
    if (UIPage *const root = ui.GetRootPage())
        if (UIPage *const console = find<UIPage>(root, "/Console", TUIPage))
            root->MoveChild(console, UIBaseObject::Top);                      // the console stays on top
    box->setRunner(runner, false);
    if (doLayout)
        box->layout();
    return box;
}

// no buttons
CuiMessageBox *CuiMessageBox::createMessageBox(const UIString &text, CallbackFunc callbackFunc, bool modal, bool runner)
{
    CuiMessageBox *const box = createMessageBox(callbackFunc, modal, runner, false);
    if (!box)
        return nullptr;
    box->setText(text, false);
    box->layout();
    return box;
}

// one button that is both the default and the cancel button
CuiMessageBox *CuiMessageBox::createMessageBox(const UIString &text, GenericButtonType type, CallbackFunc callbackFunc, bool modal, bool runner)
{
    CuiMessageBox *const box = createMessageBox(callbackFunc, modal, runner, false);
    if (!box)
        return nullptr;
    box->addButton(type, true, true, false);
    box->setText(text, false);
    box->layout();
    if (type == GBT_Yes || type == GBT_Ok)
        CuiSoundManager::play("dialog_warning");
    return box;
}

CuiMessageBox *CuiMessageBox::createInfoBox(const UIString &text, CallbackFunc callbackFunc, bool modal)
{
    return createMessageBox(text, GBT_Ok, callbackFunc, modal, false);
}

CuiMessageBox *CuiMessageBox::createWaitingBox(const UIString &text, CallbackFunc callbackFunc, bool modal)
{
    return createMessageBox(text, GBT_Cancel, callbackFunc, modal, true);
}

// the default button first, then the cancel button; without a cancel button the default one cancels too
CuiMessageBox *CuiMessageBox::createDialogBox(const UIString &text, GenericButtonType buttonDefault, GenericButtonType buttonCancel, CallbackFunc callbackFunc, bool modal)
{
    CuiMessageBox *const box = createMessageBox(callbackFunc, modal, false, true);
    if (!box)
        return nullptr;
    box->addButton(buttonDefault, true, buttonCancel == GBT_None, false);
    if (buttonCancel != GBT_None)
        box->addButton(buttonCancel, false, true, false);
    box->setText(text, false);
    box->layout();
    CuiSoundManager::play("dialog_warning");
    return box;
}

CuiMessageBox *CuiMessageBox::createOkCancelBox(const UIString &text, CallbackFunc callbackFunc, bool modal)
{
    return createDialogBox(text, GBT_Ok, GBT_Cancel, callbackFunc, modal);
}

CuiMessageBox *CuiMessageBox::createYesNoBox(const UIString &text, CallbackFunc callbackFunc, bool modal)
{
    return createDialogBox(text, GBT_Yes, GBT_No, callbackFunc, modal);
}
