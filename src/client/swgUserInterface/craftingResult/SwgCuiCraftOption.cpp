// SwgCuiCraftOption.cpp -- see SwgCuiCraftOption.h.
#include "SwgCuiCraftOption.h"

#include "ClientObject.h"
#include "CraftResultMessages.h"
#include "CraftResultHost.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsCraft.h"
#include "CuiStringVariablesManager.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "VolumeContainer.h"

const char *const SwgCuiCraftOption::MediatorName = "WS_CraftOption";
const char *const SwgCuiCraftOption::PagePath = "/Craft.Option";

namespace
{
    const char *const cs_mediatorExperiment = "WS_CraftExperiment";
    const char *const cs_mediatorCustomize = "WS_CraftCustomize";
}

SwgCuiCraftOption::SwgCuiCraftOption(UIPage &page)
: CuiMediator("SwgCuiCraftOption", page),
  UIEventCallback(),
  m_buttonSchematic(nullptr),
  m_buttonPrototype(nullptr),
  m_buttonExperiment(nullptr),
  m_transition(false),
  m_callback(new MessageDispatch::Callback),
  m_sessionEnded(false)
{
    getCodeDataObject(TUIButton, m_buttonSchematic, "ButtonSchematic", false);       // type 0xe (FATAL "Unable to find CodeData object" without it)
    getCodeDataObject(TUIButton, m_buttonPrototype, "buttonPrototype", false);
    getCodeDataObject(TUIButton, m_buttonExperiment, "buttonExperiment", false);

    setState(MS_closeable);                                                          // states |= 4

    registerMediatorObject(*m_buttonSchematic, true);
    registerMediatorObject(*m_buttonPrototype, true);
    registerMediatorObject(*m_buttonExperiment, true);
}

SwgCuiCraftOption::~SwgCuiCraftOption()
{
    m_buttonSchematic = nullptr;
    m_buttonPrototype = nullptr;
    m_buttonExperiment = nullptr;

    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiCraftOption::performActivate()
{
    m_sessionEnded = false;

    if (!CraftResultHost::isCrafting())
    {
        onSessionEnded(true);
        return;
    }

    m_buttonPrototype->SetEnabled(true);

    const bool canManufacture = CraftResultHost::host().canManufacture();
    m_buttonSchematic->SetEnabled(canManufacture);
    m_buttonSchematic->SetVisible(canManufacture);                                   // vtable +0xb4

    CuiManager::requestPointer(true);

    m_buttonExperiment->SetVisible(CraftResultHost::canExperiment());

    m_transition = false;

    m_callback->connect(*this, &SwgCuiCraftOption::onCustomize, static_cast<CraftMessages::Customize *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftOption::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));

    setIsUpdating(true);
}

void SwgCuiCraftOption::performDeactivate()
{
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiCraftOption::onCustomize, static_cast<CraftMessages::Customize *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftOption::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));

    setIsUpdating(false);
}

void SwgCuiCraftOption::OnButtonPressed(UIWidget *context)
{
    CraftResultHost::Host &host = CraftResultHost::host();

    if (context == m_buttonSchematic)
    {
        // a manufacture schematic needs room in the datapad
        const ClientObject *const datapad = host.getPlayerDatapad();
        const VolumeContainer *const volumeContainer = datapad ? static_cast<const VolumeContainer *>(datapad->getVolumeContainerProperty()) : nullptr;
        const DraftSchematicInfo *const dsi = DraftSchematicManager::findDraftSchematic(host.getCurrentDraftSchematicCrc());

        if (!volumeContainer || !dsi || dsi->getManufactureSchematicVolume() <= volumeContainer->getTotalVolume() - volumeContainer->getCurrentVolume())
        {
            host.setFinalState(CraftResultHost::FS_schem);
            host.customize();
            m_buttonSchematic->SetEnabled(false);
            return;
        }

        UIString result;
        CuiStringVariablesManager::process(CuiStringIdsCraft::err_datapad_full_prose(), Unicode::String(), Unicode::String(), Unicode::String(),
                                           dsi->getManufactureSchematicVolume(), 0.0f, result);
        host.createInfoBox(result);
    }
    else if (context == m_buttonPrototype)
    {
        host.setFinalState(CraftResultHost::FS_proto);
        host.customize();
        m_buttonPrototype->SetEnabled(false);
    }
    else if (context == m_buttonExperiment)
    {
        if (host.findCurrentStage() != Crafting::CS_experiment)
        {
            Warning("You can't do that.");
            return;
        }

        host.setFinalState(CraftResultHost::FS_none);
        deactivate();
        CuiMediatorFactory::activateInWorkspace(cs_mediatorExperiment, false, true);
    }
}

void SwgCuiCraftOption::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (m_transition)
    {
        m_transition = false;
        deactivate();

        if (CraftResultHost::host().findCurrentStage() == Crafting::CS_customize)
            CuiMediatorFactory::activateInWorkspace(cs_mediatorCustomize, false, true);
        else
            Warning("I don't know what to do");
    }
}

void SwgCuiCraftOption::onCustomize(const int &)
{
    m_transition = true;
}

void SwgCuiCraftOption::onSessionEnded(const bool &)
{
    m_sessionEnded = true;
    closeNextFrame();
}

bool SwgCuiCraftOption::close()
{
    CraftResultHost::host().stopCrafting(m_sessionEnded, false);
    return true;
}
