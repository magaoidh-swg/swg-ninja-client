// SwgCuiSceneSelection.cpp -- see SwgCuiSceneSelection.h.
#include "SwgCuiSceneSelection.h"

#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    void infoBox(const char *uiTextId) { SwgCuiLoginHost::createInfoBox(SwgCuiLoginUtil::uiText(uiTextId)); }

    int selectedIndex(UIWidget &listbox)
    {
        if (host().listboxGetSelectedIndex)
            return host().listboxGetSelectedIndex(listbox);
        SwgCuiLoginHost::reportUnimplemented("UIListbox selected index (listbox +0x114) (hook not installed)");
        return -1;
    }
}

SwgCuiSceneSelection::SwgCuiSceneSelection(UIPage &page)
: CuiMediator("SwgCuiSceneSelection", page),
  UIEventCallback(),
  m_okButton(nullptr),
  m_cancelButton(nullptr),
  m_descriptionText(nullptr),
  m_placeholderImage(nullptr),
  m_listbox(nullptr),
  m_textbox(nullptr),
  m_createButton(nullptr)
{
    getCodeDataObject(TUIButton, m_okButton, "OkButton", false);
    getCodeDataObject(TUIButton, m_cancelButton, "CancelButton", false);
    getCodeDataObject(TUIButton, m_createButton, "buttonCreate", false);
    getCodeDataObject(TUIText, m_descriptionText, "DescriptionText", false);
    getCodeDataObject(TUIImage, m_placeholderImage, "PlaceholderImage", false);
    getCodeDataObject(TUIListbox, m_listbox, "SelectionListbox", false);
    getCodeDataObject(TUITextbox, m_textbox, "textbox", false);
}

SwgCuiSceneSelection::~SwgCuiSceneSelection()
{
    m_okButton = nullptr;
    m_cancelButton = nullptr;
    m_descriptionText = nullptr;
    m_placeholderImage = nullptr;
    m_listbox = nullptr;
    m_textbox = nullptr;
    m_createButton = nullptr;
}

void SwgCuiSceneSelection::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    if (selectedIndex(*m_listbox) < 0)
    {
        if (host().listboxSelectIndex)
            host().listboxSelectIndex(*m_listbox, 0);
        else
            SwgCuiLoginHost::reportUnimplemented("UIListbox::SelectIndex (hook not installed)");
    }
    updateSelection();
    m_okButton->AddCallback(this);
    m_cancelButton->AddCallback(this);
    m_listbox->AddCallback(this);
    m_createButton->AddCallback(this);
    SwgCuiLoginHost::signalTransitionReady("SceneSelection");
}

void SwgCuiSceneSelection::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);
    m_okButton->RemoveCallback(this);
    m_cancelButton->RemoveCallback(this);
    m_listbox->RemoveCallback(this);
    m_createButton->RemoveCallback(this);
}

void SwgCuiSceneSelection::OnButtonPressed(UIWidget *context)
{
    if (context == m_createButton || context == m_okButton)
    {
        const UIString file = m_textbox->GetLocalText();
        if (file.empty())
        {
            infoBox("scene_no_scene_selected");
        }
        else if (context == m_createButton)
        {
            SwgCuiLoginHost::startTransition("SceneSelection", "AvatarCreation");
        }
        else
        {
            // the avatar the scene starts with: [ClientGame] avatarSelection, else the default human male
            const std::string &configured = SwgCuiLoginConfig::get().avatarSelection;
            const std::string avatarTemplate = configured.empty() ? std::string("object/creature/player/shared_human_male.iff") : configured;
            if (loadScene(avatarTemplate))
                deactivate();
        }
        return;
    }
    if (context == m_cancelButton)
        SwgCuiLoginHost::startTransition("SceneSelection", "LoginScreen");
}

void SwgCuiSceneSelection::updateSelection()
{
    UIString description;
    if (selectedIndex(*m_listbox) < 0)
    {
        m_textbox->SetLocalText(UIString());
    }
    else
    {
        UIString screenshot;
        UIImage *image = nullptr;
        if (m_listbox->GetProperty(UILowerString("SelectedItem.screenshot"), screenshot))
            image = static_cast<UIImage *>(getPage().GetObjectFromPath(screenshot, TUIImage));
        if (!m_listbox->GetProperty(UILowerString("SelectedItem.Description"), description))
            description.clear();
        UIString fileName;
        if (m_listbox->GetProperty(UILowerString("SelectedItem.filename"), fileName))
            m_textbox->SetLocalText(fileName);
        if (image)
        {
            // the placeholder takes over the screenshot image (its size, location and name stay)
            const UISize size = m_placeholderImage->GetSize();
            const UIPoint location = m_placeholderImage->GetLocation();
            const UINarrowString name = m_placeholderImage->GetName();
            m_placeholderImage->CopyPropertiesFrom(*image);                  // vtable +0x3c
            m_placeholderImage->SetVisible(true);
            m_placeholderImage->SetSize(size);                               // vtable +0x78
            m_placeholderImage->SetLocation(location, false);
            m_placeholderImage->SetName(name);
            m_descriptionText->SetText(description);
            return;
        }
    }
    m_placeholderImage->SetVisible(false);
    m_descriptionText->SetText(description);
}

bool SwgCuiSceneSelection::loadScene(const std::string &avatarTemplate)
{
    const UIString wide = m_textbox->GetLocalText();
    const std::string terrainFile = SwgCuiLoginUtil::uiToNarrow(wide);
    if (wide.empty())
    {
        infoBox("scene_no_scene_selected");
        return false;
    }
    if (!host().isTerrainFileValid)
        SwgCuiLoginHost::reportUnimplemented("TreeFile::exists for the scene file (hook not installed; the file is assumed to exist)");
    if (host().isTerrainFileValid && !host().isTerrainFileValid(terrainFile))
    {
        infoBox("scene_no_scene_file");
        return false;
    }
    // "Please Wait.  Loading Scene..." is shown for one UI frame, then the scene is built (which takes a while)
    void *const box = SwgCuiLoginHost::createOkCancelBox(Unicode::narrowToWide(std::string("Please Wait.  Loading Scene...")));      // string
    if (host().renderUiOnce)
        host().renderUiOnce();
    SwgCuiLoginHost::killBox(box);
    if (host().startGroundScene)
        return host().startGroundScene(terrainFile, avatarTemplate);         // new GroundScene + Game::setScene
    SwgCuiLoginHost::reportUnimplemented("GroundScene construction + Game::setScene (hook not installed)");
    return false;
}
