// SwgCuiCraftAssemblyDialogOption.cpp -- see SwgCuiCraftAssemblyDialogOption.h.
#include "SwgCuiCraftAssemblyDialogOption.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CraftSlotMatch.h"
#include "CraftingHost.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsCraft.h"
#include "Fatal.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

namespace
{
    const UILowerString s_localDescription("LocalDesc");   // initialised from the string
}

const char *const SwgCuiCraftAssemblyDialogOption::MediatorName = "SwgCuiCraftAssemblyDialogOption";

SwgCuiCraftAssemblyDialogOption::SwgCuiCraftAssemblyDialogOption(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_list(nullptr),
  m_text(nullptr),
  m_object(new CachedNetworkId),
  m_slotIndex(-1)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIList, m_list, "list", false);
    getCodeDataObject(TUIText, m_text, "text", false);

    m_text->SetPreLocalized(true);
}

SwgCuiCraftAssemblyDialogOption::~SwgCuiCraftAssemblyDialogOption()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_list = nullptr;
    m_text = nullptr;

    delete m_object;
    m_object = nullptr;
}

void SwgCuiCraftAssemblyDialogOption::performActivate()
{
    *m_object = NetworkId::cms_invalid;
    m_slotIndex = -1;

    // attempt to center the dialog
    UIPage *page = nullptr;
    getCodeDataObject(TUIPage, page, "page", true);
    if (page)
        page->Center();

    getPage().SetFocus();

    m_buttonOk->AddCallback(this);
    m_buttonCancel->AddCallback(this);
    m_list->AddCallback(this);

    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
}

void SwgCuiCraftAssemblyDialogOption::performDeactivate()
{
    m_buttonOk->RemoveCallback(this);
    m_buttonCancel->RemoveCallback(this);
    m_list->RemoveCallback(this);
}

void SwgCuiCraftAssemblyDialogOption::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        completeTransfer(static_cast<int>(m_list->GetLastSelectedRow()));
    else if (context == m_buttonCancel)
        deactivate();
}

void SwgCuiCraftAssemblyDialogOption::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_list)
        update();
}

// the description of the selected option
void SwgCuiCraftAssemblyDialogOption::update()
{
    const long index = m_list->GetLastSelectedRow();

    Unicode::String str;
    const UIData *const data = m_list->GetDataAtRow(index);
    if (data)
        data->GetProperty(s_localDescription, str);

    m_text->SetLocalText(str);
}

void SwgCuiCraftAssemblyDialogOption::setSlot(const ClientObject &transferringObject, int slotIndex, int optionIndex)
{
    UIDataSource *ds = m_list->GetDataSource();
    if (!ds)
    {
        m_list->SetDataSource(new UIDataSource);
        ds = m_list->GetDataSource();
    }
    ds->Clear();   // vtable +0x74

    CraftingHost &host = CraftingHost::get();
    const DraftSlot *const slot = host.getSlot(slotIndex);

    *m_object = NetworkId::cms_invalid;
    m_slotIndex = -1;

    if (!slot)
    {
        Warning("bad slot index");
        deactivate();
        return;
    }

    *m_object = CachedNetworkId(transferringObject);
    m_slotIndex = slotIndex;

    if (slot->options.empty())
    {
        Warning("slot has empty ingredients vector.");
        deactivate();
        return;
    }

    std::vector<int> validOptions;
    CraftSlotMatch::getValidSlotOptions(transferringObject, slotIndex, validOptions);

    if (validOptions.empty())
    {
        CuiMessageBox::createInfoBox(CuiStringIdsCraft::err_ingredient_not_for_slot().localize());
        deactivate();
        return;
    }

    const int numOptions = static_cast<int>(slot->options.size());

    if (validOptions.size() == 1)
    {
        completeTransfer(validOptions.front());
        return;
    }

    if (optionIndex >= 0)
    {
        completeTransfer(optionIndex);
        return;
    }

    const ManufactureSchematicObject *const manufactureSchematic = host.getManufactureSchematic();

    for (std::vector<int>::const_iterator it = validOptions.begin(); it != validOptions.end(); ++it)
    {
        const int index = *it;
        if (index < numOptions)
        {
            const DraftSlotOption &option = slot->options[static_cast<size_t>(index)];

            UIData *const data = new UIData;
            const Unicode::String nameStr = option.name.localize();

            data->SetName(Unicode::wideToNarrow(nameStr));
            data->SetProperty(UIList::DataProperties::LOCALTEXT, nameStr);

            Unicode::String desc;
            if (host.createOptionDescription(*slot, manufactureSchematic, index, desc))
                data->SetProperty(s_localDescription, desc);

            ds->AddChild(data);   // vtable +0x40
        }
        else
            Warning("bad option");
    }

    m_list->SelectRow(-1);
    update();
}

void SwgCuiCraftAssemblyDialogOption::completeTransfer(int optionIndex)
{
    if (optionIndex < 0)
    {
        CuiMessageBox::createInfoBox(CuiStringIdsCraft::err_no_option_selected().localize());
        return;
    }

    CraftingHost::get().transferToSlot(m_object->getNetworkId(), m_slotIndex, optionIndex);
    deactivate();
}
