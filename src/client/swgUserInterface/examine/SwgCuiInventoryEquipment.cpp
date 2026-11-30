// SwgCuiInventoryEquipment.cpp -- see SwgCuiInventoryEquipment.h.
#include "SwgCuiInventoryEquipment.h"

#include "ClientObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UIWidget.h"
#include "Vector.h"

namespace
{
    // 0x18c... the constants are float literals: the 3.1415927f of is the yaw of the centre button
    const float cs_pi = 3.14159274101257324f;       // 0x40490fdb
}

float SwgCuiInventoryEquipment::getTurnStep()
{
    // fld; fmul (0.25f); fstp -- a power of two scale, exact in float
    static const float s_step = cs_pi * 0.25f;
    return s_step;
}

SwgCuiInventoryEquipment::SwgCuiInventoryEquipment(UIPage &page)
: CuiMediator("SwgCuiInventoryEquipment", page),
  UIEventCallback(),
  m_paperdoll(nullptr),
  m_zoomInButton(nullptr),
  m_zoomOutButton(nullptr),
  m_leftButton(nullptr),
  m_rightButton(nullptr),
  m_centerButton(nullptr),
  m_label(nullptr),
  m_callback(new MessageDispatch::Callback)
{
    UIWidget *characterViewer = nullptr;
    getCodeDataObject(TUIWidget, characterViewer, "CharacterViewer", false);
    m_paperdoll = dynamic_cast<ExamineHost::Paperdoll *>(characterViewer);            // __RTDynamicCast to CuiWidget3dPaperdoll
    getCodeDataObject(TUIButton, m_zoomInButton, "zoomInButton", false);
    getCodeDataObject(TUIButton, m_zoomOutButton, "zoomOutButton", false);
    getCodeDataObject(TUIButton, m_leftButton, "leftButton", false);
    getCodeDataObject(TUIButton, m_rightButton, "rightButton", false);                // Fatal "Unable to find CodeData object"
    getCodeDataObject(TUIButton, m_centerButton, "centerButton", false);
    getCodeDataObject(TUIText, m_label, "label", false);

    if (m_paperdoll)
        registerMediatorObject(m_paperdoll->widget(), true);
    registerMediatorObject(*m_zoomInButton, true);
    registerMediatorObject(*m_zoomOutButton, true);
    registerMediatorObject(*m_leftButton, true);
    registerMediatorObject(*m_rightButton, true);
    registerMediatorObject(*m_centerButton, true);
}

SwgCuiInventoryEquipment::~SwgCuiInventoryEquipment()
{
    deactivate();
    setObject(nullptr);
    m_paperdoll = nullptr;
    m_zoomInButton = nullptr;
    m_zoomOutButton = nullptr;
    m_leftButton = nullptr;
    m_rightButton = nullptr;
    m_centerButton = nullptr;
    m_label = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiInventoryEquipment::performActivate()
{
    m_paperdoll->setPaused(false);
}

void SwgCuiInventoryEquipment::performDeactivate()
{
    m_paperdoll->setPaused(true);
    setObject(nullptr);
}

void SwgCuiInventoryEquipment::setObject(ClientObject *object)
{
    if (m_paperdoll)
    {
        m_paperdoll->setAutoComputeMinimumVectorFromExtent(true);
        m_paperdoll->setAlterObject(false);
        m_paperdoll->setObject(object, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, getCameraTop(), getCameraDepth()));
    }
    if (m_label)
        m_label->SetLocalText(object ? object->getObjectName() : UIString());
}

void SwgCuiInventoryEquipment::OnButtonPressed(UIWidget *context)
{
    if (!m_paperdoll)
        return;

    if (context == m_zoomInButton)
    {
        m_paperdoll->setTargetZoom(m_paperdoll->getTargetZoom() + getZoomStep());
        m_paperdoll->setZoomInterpolating(true);
    }
    else if (context == m_zoomOutButton)
    {
        m_paperdoll->setTargetZoom(m_paperdoll->getTargetZoom() - getZoomStep());
        m_paperdoll->setZoomInterpolating(true);
    }
    else if (context == m_leftButton)
    {
        m_paperdoll->setObjectYaw(m_paperdoll->getObjectYaw() - getTurnStep());
        m_paperdoll->setRotateSpeed(0.0f);
    }
    else if (context == m_rightButton)
    {
        m_paperdoll->setObjectYaw(m_paperdoll->getObjectYaw() + getTurnStep());
        m_paperdoll->setRotateSpeed(0.0f);
    }
    else if (context == m_centerButton)
    {
        m_paperdoll->setTargetZoom(0.0f);
        m_paperdoll->setZoomInterpolating(true);
        m_paperdoll->setRotateSpeed(0.0f);
        m_paperdoll->setObjectYaw(cs_pi);
    }
}
