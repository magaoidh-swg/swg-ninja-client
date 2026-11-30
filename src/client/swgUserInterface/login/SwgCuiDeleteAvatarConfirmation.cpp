// SwgCuiDeleteAvatarConfirmation.cpp -- see SwgCuiDeleteAvatarConfirmation.h.
#include "SwgCuiDeleteAvatarConfirmation.h"

#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"

SwgCuiDeleteAvatarConfirmation::SwgCuiDeleteAvatarConfirmation(UIPage &page)
: CuiMediator("SwgCuiDeleteAvatarConfirmation", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_textBoxAvatar(nullptr),
  m_textInstructions(nullptr)
{
    setState(MS_closeable);                                                         // states |= 4
    setState(MS_closeDeactivates);                                                  // states |= 0x4000
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    registerMediatorObject(*m_buttonOk, true);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonCancel, true);
    getCodeDataObject(TUITextbox, m_textBoxAvatar, "textBoxAvatar", false);
    registerMediatorObject(*m_textBoxAvatar, true);
    m_textBoxAvatar->SetLocalText(UIString());
    getCodeDataObject(TUIText, m_textInstructions, "textInstructions", false);
    registerMediatorObject(*m_textInstructions, true);
    m_textInstructions->SetLocalText(UIString());
}

SwgCuiDeleteAvatarConfirmation::~SwgCuiDeleteAvatarConfirmation()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_textBoxAvatar = nullptr;
    m_textInstructions = nullptr;
}

void SwgCuiDeleteAvatarConfirmation::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        confirm();
    else if (context == m_buttonCancel)
        deactivate();
}

void SwgCuiDeleteAvatarConfirmation::setAvatar(const CuiLoginManagerAvatarInfo &avatar)
{
    m_avatar = avatar;                                                              // name, template, id, cluster id, planet
    const CuiLoginManagerClusterInfo *const cluster = CuiLoginManager::findClusterInfo(m_avatar.clusterId);
    if (!cluster)
    {
        deactivate();
        return;
    }
    // instruction text: request + name label + avatar name + "\n" + galaxy label + cluster name + "\n\n" + confirm text + "delete " + avatar name
    Unicode::String text = SwgCuiLoginUtil::uiText("avatar_delete_request");
    text += SwgCuiLoginUtil::uiText("avatar_delete_name");
    text += m_avatar.name;
    text += Unicode::narrowToWide(std::string("\n"));
    text += SwgCuiLoginUtil::uiText("avatar_delete_galaxy");
    text += Unicode::narrowToWide(cluster->name);
    text += Unicode::narrowToWide(std::string("\n\n"));
    text += SwgCuiLoginUtil::uiText("avatar_delete_confirm");
    text += Unicode::narrowToWide(std::string("delete "));
    text += m_avatar.name;
    m_textInstructions->SetLocalText(SwgCuiLoginUtil::toUIString(text));
}

void SwgCuiDeleteAvatarConfirmation::confirm()
{
    const UIString typed = m_textBoxAvatar->GetLocalText();
    if (typed.empty())
        return;
    Unicode::String expected = Unicode::narrowToWide(std::string("delete "));
    expected += m_avatar.name;
    if (SwgCuiLoginUtil::toUnicodeString(typed) == expected)
    {
        MessageDispatch::Transceiver<const CuiLoginManagerAvatarInfo &, Message::DeleteAvatarConfirmation> transceiver;
        transceiver.emitMessage(m_avatar);
        deactivate();
        m_textBoxAvatar->SetLocalText(UIString());
        return;
    }
    Unicode::String text = SwgCuiLoginUtil::uiText("avatar_delete_notmatch");
    text += SwgCuiLoginUtil::uiText("avatar_delete_you_entered");
    text += SwgCuiLoginUtil::toUnicodeString(typed);
    text += Unicode::narrowToWide(std::string("\n"));
    text += SwgCuiLoginUtil::uiText("avatar_delete_required");
    text += expected;
    SwgCuiLoginHost::createInfoBox(text);
}
