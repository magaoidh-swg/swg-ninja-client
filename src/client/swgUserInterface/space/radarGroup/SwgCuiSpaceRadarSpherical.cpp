// SwgCuiSpaceRadarSpherical.cpp -- see SwgCuiSpaceRadarSpherical.h.
#include "SwgCuiSpaceRadarSpherical.h"
#include "SpaceRadarServices.h"

#include "Game.h"
#include "ShipObject.h"
#include "SwgCuiSpaceRadarSphericalBlipPane.h"
#include "UIColorEffector.h"
#include "UIEffector.h"
#include "UIEllipse.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cfloat>
#include <climits>

const char *const SwgCuiSpaceRadarSpherical::MediatorName = "SwgCuiSpaceRadarSpherical";

namespace
{
    const int kSlotArmorFront = 4;      // push 4
    const int kSlotArmorBack = 5;       // push 5
}

SwgCuiSpaceRadarSpherical::SwgCuiSpaceRadarSpherical(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_blipPane(nullptr),
  m_pageSquare(nullptr),
  m_lastCoord(LONG_MIN, LONG_MIN),                                         // 0x80000000, 0x80000000
  m_lastSize(0, 0),
  m_frontShields(new EllipseVector),
  m_backShields(new EllipseVector),
  m_frontArmor(new EllipseVector),
  m_backArmor(new EllipseVector),
  m_shieldOverDriveEffector(nullptr),
  m_shieldPage(nullptr),
  m_shieldEffectorEnabled(false)
{
    getCodeDataObject(TUIPage, m_pageSquare, "square", false);

    UIImage *arrowImage = nullptr;
    UIImage *arrowWaypointImage = nullptr;
    UIImage *arrowBracket = nullptr;
    UIImage *arrowGroupImage = nullptr;
    getCodeDataObject(TUIImage, arrowImage, "arrow", false);
    getCodeDataObject(TUIImage, arrowWaypointImage, "arrowWaypoint", false);
    getCodeDataObject(TUIImage, arrowBracket, "arrowBracket", false);
    getCodeDataObject(TUIImage, arrowGroupImage, "arrowGroup", false);

    UIColorEffector *effectorWaypoint = nullptr;
    getCodeDataObject(TUIColorEffector, effectorWaypoint, "effectorWaypoint", false);
    arrowWaypointImage->ExecuteEffector(*effectorWaypoint);

    arrowImage->SetVisible(false);                                         // vtable +0xb4
    arrowWaypointImage->SetVisible(false);
    arrowBracket->SetVisible(false);
    arrowGroupImage->SetVisible(false);

    getPage().SetVisible(true);
    setLockedAspectRatio(UIFloatPoint::one);

    UIWidget *const blipPaneParent = arrowImage->GetParentWidget();
    blipPaneParent->SetVisible(false);

    UIString packValue;
    blipPaneParent->GetProperty(UIWidget::PropertyName::PackSize, packValue);
    blipPaneParent->GetProperty(UIWidget::PropertyName::PackLocation, packValue);

    {
        UIImage *blip = nullptr;
        UIImage *blipCorpse = nullptr;
        UIImage *blipWaypoint = nullptr;
        UIImage *blipStructure = nullptr;
        UIImage *blipBracket = nullptr;
        UIImage *blipGroup = nullptr;
        getCodeDataObject(TUIImage, blip, "blipDefault", false);
        getCodeDataObject(TUIImage, blipCorpse, "blipCorpse", false);
        getCodeDataObject(TUIImage, blipWaypoint, "blipWaypoint", false);
        getCodeDataObject(TUIImage, blipStructure, "blipStructure", false);
        getCodeDataObject(TUIImage, blipBracket, "blipBracket", false);
        getCodeDataObject(TUIImage, blipGroup, "blipGroup", false);

        blipWaypoint->ExecuteEffector(*effectorWaypoint);

        m_blipPane = new BlipPane(*blip, *blipCorpse, *blipWaypoint, *blipStructure, *blipBracket, *blipGroup);       // 0x130 bytes
        m_pageSquare->InsertChildAfter(m_blipPane, blipPaneParent);                       // vtable +0xe8
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackSize, packValue);
        m_blipPane->SetProperty(UIWidget::PropertyName::PackSize, packValue);             // vtable +0x2c
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackLocation, packValue);
        m_blipPane->SetProperty(UIWidget::PropertyName::PackLocation, packValue);
        m_blipPane->SetRect(blipPaneParent->GetRect());                                   // vtable +0x74
        m_blipPane->Attach(nullptr);                                                      // vtable +0x10
    }

    {
        UIEllipse *ellipse = nullptr;
        getCodeDataObject(TUIEllipse, ellipse, "shieldsFrontLeft", false);
        m_frontShields->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "shieldsFrontRight", false);
        m_frontShields->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "shieldsBackLeft", false);
        m_backShields->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "shieldsBackRight", false);
        m_backShields->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "armorFrontLeft", false);
        m_frontArmor->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "armorFrontRight", false);
        m_frontArmor->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "armorBackLeft", false);
        m_backArmor->push_back(ellipse);
        getCodeDataObject(TUIEllipse, ellipse, "armorBackRight", false);
        m_backArmor->push_back(ellipse);
    }

    getCodeDataObject(TUIEffector, m_shieldOverDriveEffector, "shieldOverDriveEffector", false);     // 0x42
    getCodeDataObject(TUIPage, m_shieldPage, "shieldPage", false);

    registerMediatorObject(getPage(), true);
    registerMediatorObject(*m_shieldPage, true);
}

SwgCuiSpaceRadarSpherical::~SwgCuiSpaceRadarSpherical()
{
    if (m_blipPane)
    {
        m_blipPane->Detach(nullptr);                                       // vtable +0x14
        m_blipPane = nullptr;
    }
    m_pageSquare = nullptr;

    delete m_frontShields;
    m_frontShields = nullptr;
    delete m_backShields;
    m_backShields = nullptr;
    delete m_frontArmor;
    m_frontArmor = nullptr;
    delete m_backArmor;
    m_backArmor = nullptr;

    m_shieldOverDriveEffector = nullptr;
    m_shieldPage = nullptr;
}

void SwgCuiSpaceRadarSpherical::performActivate() { setIsUpdating(true); }

void SwgCuiSpaceRadarSpherical::performDeactivate()
{
    setIsUpdating(false);
    enableShieldEffector(false);
}

void SwgCuiSpaceRadarSpherical::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    updateShieldEffector();

    const UISize &size = getPage().GetSize();
    if (size.x != m_lastSize.x || size.y != m_lastSize.y)
    {
        const UIWidget *const parent = m_pageSquare->GetParentWidget();
        const long smaller = parent->GetSize().y < parent->GetSize().x ? parent->GetSize().y : parent->GetSize().x;
        m_pageSquare->SetSize(UISize(smaller, smaller));                   // vtable +0x78
        m_pageSquare->Center();
        m_pageSquare->ForcePackChildren();
        m_lastSize = size;
    }

    if (m_blipPane)
        m_blipPane->update(deltaTimeSecs);

    ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (ship)
    {
        updateEllipseVector(m_frontShields, ship->getShieldHitpointsFrontCurrent(), ship->getShieldHitpointsFrontMaximum());
        updateEllipseVector(m_backShields, ship->getShieldHitpointsBackCurrent(), ship->getShieldHitpointsBackMaximum());
        updateEllipseVector(m_frontArmor, ship->getComponentArmorHitpointsCurrent(kSlotArmorFront), ship->getComponentArmorHitpointsMaximum(kSlotArmorFront));
        updateEllipseVector(m_backArmor, ship->getComponentArmorHitpointsCurrent(kSlotArmorBack), ship->getComponentArmorHitpointsMaximum(kSlotArmorBack));
        return;
    }
    updateEllipseVector(m_frontShields, 0.0f, 0.0f);
    updateEllipseVector(m_backShields, 0.0f, 0.0f);
    updateEllipseVector(m_frontArmor, 0.0f, 0.0f);
    updateEllipseVector(m_backArmor, 0.0f, 0.0f);
}

void SwgCuiSpaceRadarSpherical::updateEllipseVector(EllipseVector *vec, float num, float den)
{
    const X87::Rounder r;
    float percent;
    if (den <= FLT_MIN)
        percent = 0.0f;
    else
    {
        percent = static_cast<float>(r.full(static_cast<double>(num) / den));        // fdiv, fstp dword: rounded to 24 bits with the x87 exponent range, then to a float (a denormal quotient rounds twice)
        if (percent < 0.0f)
            percent = 0.0f;
        else if (1.0f < percent)
            percent = 1.0f;
    }

    const bool visible = num > 0.0f && den > 0.0f;
    for (EllipseVector::const_iterator i = vec->begin(); i != vec->end(); ++i)
    {
        if (*i)
        {
            (*i)->SetVisible(visible);                                     // vtable +0xb4
            (*i)->SetPercent(percent);
        }
    }
}

void SwgCuiSpaceRadarSpherical::enableShieldEffector(bool enabled)
{
    if (enabled == m_shieldEffectorEnabled)
        return;
    m_shieldEffectorEnabled = enabled;
    if (enabled)
        m_shieldPage->ExecuteEffector(*m_shieldOverDriveEffector);
    else
        m_shieldPage->CancelEffector(*m_shieldOverDriveEffector);
}

void SwgCuiSpaceRadarSpherical::updateShieldEffector()
{
    bool enable = false;
    const ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (ship)
    {
        if (ship->getShieldHitpointsFrontMaximum() > 0.0f && ship->getShieldHitpointsFrontMaximum() < ship->getShieldHitpointsFrontCurrent())
            enable = true;
        else if (ship->getShieldHitpointsBackMaximum() > 0.0f && ship->getShieldHitpointsBackMaximum() < ship->getShieldHitpointsBackCurrent())
            enable = true;
    }
    enableShieldEffector(enable);
}
