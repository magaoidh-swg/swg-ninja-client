// SwgCuiAvatarCustomize2.cpp -- see SwgCuiAvatarCustomize2.h.
#include "SwgCuiAvatarCustomize2.h"

#include "CuiColorPicker.h"
#include "CuiMessageBox.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIVolumePage.h"

namespace
{
    bool s_purgePoolOnDeactivate = false;
    bool s_purgeExtraPoolMembersOnDeactivate = false;
}

bool SwgCuiAvatarCustomize2::purgePoolOnDeactivate() { return s_purgePoolOnDeactivate; }
bool SwgCuiAvatarCustomize2::purgeExtraPoolMembersOnDeactivate() { return s_purgeExtraPoolMembersOnDeactivate; }

void SwgCuiAvatarCustomize2::onMessageBoxClosedConfirmCancel(const CuiMessageBox &box)
{
    applyConfirmCancelAnswer(box.completedAffirmative());                            // button type 4 (Yes) or 1 (Ok)
}

void SwgCuiAvatarCustomize2::applyConfirmCancelAnswer(bool affirmative)
{
    if (affirmative)
    {
        s_purgePoolOnDeactivate = true;
        // back to the species screen
        SwgCuiLoginHost::startTransition("AvatarCustomize", "AvatarCreation");
    }
}

SwgCuiAvatarCustomize2::SwgCuiAvatarCustomize2(UIPage &page)
: SwgCuiAvatarCustomizationBase("SwgCuiAvatarCustomize2", page),
  m_okButton(nullptr),
  m_cancelButton(nullptr),
  m_buttonRandom(nullptr),
  m_buttonRandomAll(nullptr)
{
    getCodeDataObject(TUIButton, m_okButton, "buttonNext", false);
    getCodeDataObject(TUIButton, m_cancelButton, "buttonPrev", false);
    getCodeDataObject(TUIButton, m_buttonRandom, "buttonRandom", false);
    getCodeDataObject(TUIButton, m_buttonRandomAll, "buttonRandomAll", false);

    registerMediatorObject(*m_okButton, true);
    registerMediatorObject(*m_cancelButton, true);
    registerMediatorObject(*m_buttonRandom, true);
    registerMediatorObject(*m_buttonRandomAll, true);
}

SwgCuiAvatarCustomize2::~SwgCuiAvatarCustomize2()
{
    m_buttonRandom = nullptr;
    m_buttonRandomAll = nullptr;
}

void SwgCuiAvatarCustomize2::performActivate()
{
    SwgCuiAvatarCustomizationBase::performActivate();

    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);

    s_purgePoolOnDeactivate = false;
    s_purgeExtraPoolMembersOnDeactivate = false;

    setObject(SwgCuiAvatarCreationHelper::getCreature(), 0);
    SwgCuiAvatarCreationHelper::purgeExtraPoolMembers();

    if (!SwgCuiAvatarCreationHelper::getCreatureCustomized())
    {
        randomize(true);
        OnVolumePageSelectionChanged(m_hairVolumePage);                              // callback slot 24
        SwgCuiAvatarCreationHelper::setCreatureCustomized(true);
    }
}

void SwgCuiAvatarCustomize2::performDeactivate()
{
    if (s_purgePoolOnDeactivate)
    {
        SwgCuiAvatarCreationHelper::purgePool(false);
        s_purgePoolOnDeactivate = false;
    }
    else if (s_purgeExtraPoolMembersOnDeactivate)
    {
        SwgCuiAvatarCreationHelper::purgeExtraPoolMembers();
        s_purgeExtraPoolMembersOnDeactivate = false;
    }

    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);

    SwgCuiAvatarCustomizationBase::performDeactivate();
}

void SwgCuiAvatarCustomize2::OnButtonPressed(UIWidget *context)
{
    SwgCuiAvatarCustomizationBase::OnButtonPressed(context);

    if (context == m_okButton)
    {
        setObject(nullptr, 0);                                                       // nothing happens for a null object
        SwgCuiLoginHost::startTransition("AvatarCustomize", "AvatarSetupProf");
    }
    else if (context == m_cancelButton)
    {
        // "are you sure you want to cancel?"; the answer is handled
        CuiMessageBox::createYesNoBox(SwgCuiLoginUtil::uiTextUI("avatar_create_confirm_cancel"), &SwgCuiAvatarCustomize2::onMessageBoxClosedConfirmCancel, true);
    }
    else if (context == m_buttonRandom)
        randomize(false);
    else if (context == m_buttonRandomAll)
        randomize(true);
}

void SwgCuiAvatarCustomize2::updateSelectedHairColorState()
{
    SwgCuiAvatarCustomizationBase::updateSelectedHairColorState();
    setColorPickerColumnAndMaxIndexes();
}

void SwgCuiAvatarCustomize2::setGroup(const std::string &groupName)
{
    SwgCuiAvatarCustomizationBase::setGroup(groupName);
    setColorPickerColumnAndMaxIndexes();
}

void SwgCuiAvatarCustomize2::setColorPickerColumnAndMaxIndexes() const
{
    SwgCuiCustomizationHost::Services &chost = SwgCuiCustomizationHost::services();
    for (int i = 0; i < 2; ++i)
    {
        CuiColorPicker *const picker = m_colorPicker[i];
        if (!picker)
            continue;
        SwgCuiCustomizationHost::PaletteValues values;
        if (!chost.pickerPaletteValues && !chost.pickerPaletteValuesForPicker)
        {
            SwgCuiCreationHost::unimplemented("SharedImageDesignerManager::getPaletteValuesForPaletteAndLevel for the palette of the colour pickers (SwgCuiCustomizationHost::Services::pickerPaletteValues)");
            return;
        }
        if (!(chost.pickerPaletteValuesForPicker ? chost.pickerPaletteValuesForPicker(*picker, values) : chost.pickerPaletteValues(i, values)))
            continue;
        picker->setColumns(values.columns);
        picker->setMaximumPaletteIndex(values.maxIndex);
        picker->layoutSwatches();
    }
}
