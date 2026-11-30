// SwgCuiSpaceRadarPlanar.cpp -- see SwgCuiSpaceRadarPlanar.h.
#include "SwgCuiSpaceRadarPlanar.h"

#include "ClientObject.h"
#include "ClientWorld.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "Game.h"
#include "SharedWaypointObjectTemplate.h"
#include "UIGBuffer.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cmath>
#include <vector>

const char *const SwgCuiSpaceRadarPlanar::MediatorName = "SwgCuiSpaceRadarPlanar";
const float SwgCuiSpaceRadarPlanar::DecayTime = 3.0f;
const float SwgCuiSpaceRadarPlanar::ViewAngle = 0.5235988f;                              // 30 degrees, the argument

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Blip

SwgCuiSpaceRadarPlanar::Blip::Blip(SwgCuiSpaceRadarPlanar &radar)
: m_radar(&radar),
  m_decayTimer(0.0f),
  m_blipvert(0.0f, 0.0f, 0.0f),
  m_unused(false),
  m_imageHead(radar.newHeadImage()),
  m_imageTail(radar.newTailImage())
{
}

SwgCuiSpaceRadarPlanar::Blip::~Blip()
{
    m_radar->deleteWidget(m_imageHead);
    m_imageHead = nullptr;
    m_radar->deleteWidget(m_imageTail);
    m_imageTail = nullptr;
}

void SwgCuiSpaceRadarPlanar::Blip::setVisible(bool visible)
{
    if (m_imageHead)
        m_imageHead->SetVisible(visible);                                                // vtable +0xb4
    if (m_imageTail)
        m_imageTail->SetVisible(visible);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceRadarPlanar::SwgCuiSpaceRadarPlanar(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_transformView(),
  m_blipCache(new std::set<Blip *>),
  m_blipMap(new std::map<NetworkId, Blip *>),
  m_headImage(nullptr),
  m_tailImage(nullptr),
  m_gbuffer(new UIGBuffer)                                                               // 0x110 bytes
{
    m_viewOffset[0] = m_viewOffset[1] = m_viewOffset[2] = 0.0f;
    m_viewScale[0] = m_viewScale[1] = m_viewScale[2] = 0.0f;

    getCodeDataObject(TUIWidget, m_headImage, "blipHead", false);
    if (m_headImage)
    {
        m_headImage->SetVisible(false);                                                  // vtable +0xb4
        m_headImage->SetEnabled(false);
    }
    getCodeDataObject(TUIWidget, m_tailImage, "blipTail", false);
    if (m_tailImage)
    {
        m_tailImage->SetVisible(false);
        m_tailImage->SetEnabled(false);
    }

    m_gbuffer->Attach(nullptr);                                                          // vtable +0x10
    getPage().AddChild(m_gbuffer);                                                       // vtable +0x40
    m_gbuffer->Link();                                                                   // vtable +0x68
    m_gbuffer->Center();
    m_gbuffer->SetVisible(true);
    m_gbuffer->SetEnabled(true);
    registerMediatorObject(getPage(), true);

    m_transformView.yaw_l(ViewAngle);
    m_transformView.pitch_l(ViewAngle);
}

SwgCuiSpaceRadarPlanar::~SwgCuiSpaceRadarPlanar()
{
    m_gbuffer->Detach(nullptr);                                                          // vtable +0x14
    m_gbuffer = nullptr;
    for (std::map<NetworkId, Blip *>::iterator i = m_blipMap->begin(); i != m_blipMap->end(); ++i)
        blipRelinquish(i->second);
    delete m_blipMap;
    m_blipMap = nullptr;
    for (std::set<Blip *>::iterator i = m_blipCache->begin(); i != m_blipCache->end(); ++i)
        delete *i;                                                                       // operator delete
    delete m_blipCache;
    m_blipCache = nullptr;
}

void SwgCuiSpaceRadarPlanar::performActivate() { setIsUpdating(true); }                  // slot 9
void SwgCuiSpaceRadarPlanar::performDeactivate() { setIsUpdating(false); }               // slot 10

void SwgCuiSpaceRadarPlanar::update(float deltaTimeSecs)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    resetViewInfo();
    m_gbuffer->ClearBuffer();
    const Vector position = player->getTransform_o2w().getPosition_p();
    const Transform &playerTransform = player->getTransform_o2w();
    const float range = Game::getSpaceRadarRange();
    ClientWorld::ObjectVector objects;
    ClientWorld::findObjectsInRange(position, range, objects);
    for (ClientWorld::ObjectVector::const_iterator i = objects.begin(); i != objects.end(); ++i)
    {
        ClientObject *const object = dynamic_cast<ClientObject *>(*i);
        if (object && object->isActive() && object->getAppearance() && object->getObjectType() != SharedWaypointObjectTemplate::tag)   // 0x28, vs 'SWAY'
            updateBlipFor(object, playerTransform);
    }
    decayBlips(deltaTimeSecs);
}

void SwgCuiSpaceRadarPlanar::resetViewInfo()
{
    X87::Rounder r;
    m_viewOffset[2] = 0.0f;
    m_viewOffset[0] = 1.0f;
    m_viewOffset[1] = 1.0f;
    m_viewScale[2] = 1.0f;
    m_viewScale[0] = static_cast<float>(r(static_cast<double>(getPage().GetSize().x) * 0.5));          // fild [page+0x34], fmul (0.5)
    m_viewScale[1] = static_cast<float>(r(static_cast<double>(getPage().GetSize().y) * 0.5));          // [page+0x38]
}

void SwgCuiSpaceRadarPlanar::getViewOffset(const Vector &v, UIPoint &out) const
{
    X87::Rounder r;
    const double s = r(1.0 / static_cast<double>(Game::getSpaceRadarRange()));           // fdivr (1.0f)
    const float a = static_cast<float>(r(s * static_cast<double>(v.y)));                 // fstp [ebp-8]
    const float c = static_cast<float>(r(r(s * static_cast<double>(v.x)) + static_cast<double>(m_viewOffset[0])));      // fadd [this+0xb8], fstp [ebp-0x18]
    const float d = static_cast<float>(r(static_cast<double>(a) + static_cast<double>(m_viewOffset[1])));            // fadd [this+0xbc], fstp [ebp-0x14]
    // (the z term, s * v.z + [this+0xc0], is computed and never used)
    const double px = r(static_cast<double>(c) * static_cast<double>(m_viewScale[0]));                                 // fmul [this+0xc4]
    const double py = r(r(static_cast<double>(m_viewScale[1]) + static_cast<double>(m_viewScale[1])) - r(static_cast<double>(d) * static_cast<double>(m_viewScale[1])));   // 2 * [this+0xc8] - d * [this+0xc8]
    out.y = static_cast<long>(py);                                                       // __ftol (truncation)
    out.x = static_cast<long>(px);
}

void SwgCuiSpaceRadarPlanar::updateBlipFor(const Object *obj, const Transform &playerTransform)
{
    if (!obj)
        return;
    Blip *const blip = getBlipReference(obj->getNetworkId());
    if (!blip)
        return;
    blip->m_decayTimer = DecayTime;
    blip->m_blipvert = obj->getTransform_o2w().getPosition_p();                          // elements +0xc, +0x1c, +0x2c

    Vector local(0.0f, 0.0f, 0.0f);
    playerTransform.rotateTranslate_p2l(&blip->m_blipvert, &local, 1);
    const float depth = local.y;                                                         // [ebp+0xc] = [ebp-0x1c]
    Vector rotated(0.0f, 0.0f, 0.0f);
    m_transformView.rotate_p2l(&local, &rotated, 1);                                      // on +0x88
    UIPoint head(0, 0);
    getViewOffset(rotated, head);

    long halfHeadWidth = 0;
    if (blip->m_imageHead)
    {
        blip->m_imageHead->SetLocation(head, false);
        m_gbuffer->AddWidget(blip->m_imageHead, depth);
        const long width = blip->m_imageHead->GetWidth();
        halfHeadWidth = (width - (width >> 31)) >> 1;                                    // cdq; sub eax, edx; sar 1
    }

    if (blip->m_imageTail)
    {
        const bool isAbove = !(depth < 0.0f);                                            // fcomp [0]; test ah, 1
        local.y = 0.0f;
        Vector rotatedFlat(0.0f, 0.0f, 0.0f);
        m_transformView.rotate_p2l(&local, &rotatedFlat, 1);
        UIPoint tail(0, 0);
        getViewOffset(rotatedFlat, tail);
        head.x += halfHeadWidth;
        tail.x += halfHeadWidth;
        blip->m_imageTail->SetLocation(isAbove ? head : tail, false);
        long height = tail.y - head.y;
        const long sign = height >> 31;
        height = (height ^ sign) - sign;                                                 // abs
        blip->m_imageTail->SetHeight(height);                                            // vtable +0x80
        blip->m_imageTail->SetWidth(1);                                                  // vtable +0x7c
        m_gbuffer->AddWidget(blip->m_imageTail, depth);
    }
}

void SwgCuiSpaceRadarPlanar::decayBlips(float timeDelta)
{
    for (std::map<NetworkId, Blip *>::iterator i = m_blipMap->begin(); i != m_blipMap->end();)
    {
        Blip *const blip = i->second;
        blip->m_decayTimer = static_cast<float>(static_cast<double>(blip->m_decayTimer) - static_cast<double>(timeDelta));   // fsub, fst
        if (blip->m_decayTimer >= 0.0f)
            ++i;
        else
        {
            const NetworkId id = i->first;
            ++i;                                                                         // the successor is taken first
            blipRelinquishById(id);
        }
    }
}

void SwgCuiSpaceRadarPlanar::blipRelinquish(Blip *blip)
{
    if (!blip)
        return;
    blip->setVisible(false);
    // the image inserts the blip into the cache only when the cache already holds it (the tree find is tested against end by mistake): a no-op
    if (m_blipCache->find(blip) != m_blipCache->end())
        m_blipCache->insert(blip);
}

void SwgCuiSpaceRadarPlanar::blipRelinquishById(const NetworkId &id)
{
    const std::map<NetworkId, Blip *>::iterator i = m_blipMap->find(id);
    if (i != m_blipMap->end())
    {
        blipRelinquish(i->second);
        m_blipMap->erase(i);
    }
}

SwgCuiSpaceRadarPlanar::Blip *SwgCuiSpaceRadarPlanar::getBlipReference(const NetworkId &id)
{
    const std::map<NetworkId, Blip *>::iterator i = m_blipMap->find(id);
    if (i != m_blipMap->end())
        return i->second;
    Blip *const blip = blipAcquire();
    m_blipMap->insert(std::make_pair(id, blip));
    return blip;
}

SwgCuiSpaceRadarPlanar::Blip *SwgCuiSpaceRadarPlanar::blipAcquire()
{
    Blip *blip = nullptr;
    if (!m_blipCache->empty())
    {
        blip = *m_blipCache->begin();
        m_blipCache->erase(blip);
    }
    if (!blip)
    {
        blip = new Blip(*this);                                                          // 0x20 bytes
        m_blipCache->insert(blip);
    }
    return blip;
}

UIWidget *SwgCuiSpaceRadarPlanar::duplicate(const UIWidget *source)
{
    UIWidget *const image = dynamic_cast<UIWidget *>(source->DuplicateObject());         // vtable +0x6c
    getPage().AddChild(image);                                                           // vtable +0x40
    image->Attach(nullptr);                                                              // vtable +0x10
    image->Link();                                                                       // vtable +0x68
    image->Center();
    image->SetEnabled(true);
    image->SetVisible(false);
    return image;
}

UIWidget *SwgCuiSpaceRadarPlanar::newHeadImage() { return duplicate(m_headImage); }
UIWidget *SwgCuiSpaceRadarPlanar::newTailImage() { return duplicate(m_tailImage); }

void SwgCuiSpaceRadarPlanar::deleteWidget(UIWidget *widget)
{
    if (!widget)
        return;
    getPage().RemoveChild(widget);                                                       // vtable +0x44
    widget->SetEnabled(false);
    widget->SetVisible(false);
    widget->Detach(nullptr);                                                             // vtable +0x14
}

SwgCuiSpaceRadarPlanar::Blip *SwgCuiSpaceRadarPlanar::findBlip(const NetworkId &id) const
{
    const std::map<NetworkId, Blip *>::const_iterator i = m_blipMap->find(id);
    return i == m_blipMap->end() ? nullptr : i->second;
}
