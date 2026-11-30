// SwgCuiAllTargets.cpp -- see SwgCuiAllTargets.h.
#include "SwgCuiAllTargets.h"

#include "AllTargetsMath.h"
#include "Fatal.h"
#include "UIString.h"
#include "UIOpacityEffector.h"
#include "UISizeEffector.h"
#include "UIText.h"
#include "UITypes.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace
{
    // the per-frame scratch of drawTargets: the objects found around the camera (file statics in the original, cleared at the start of
    // every frame) and the status windows ordered by squared distance
    std::vector<CombatHud::ObjectId> s_targets;
    std::multimap<float, CombatHud::TargetStatusPanel *> s_statusByDistance;

    // the first position whose element is not smaller than `key` (a plain binary search; the vector is allowed to be unsorted after an append, exactly
    // like the original's second search)
    size_t lowerBound(const std::vector<CombatHud::ObjectId> &v, CombatHud::ObjectId key)
    {
        size_t first = 0;
        size_t count = v.size();
        while (count > 0)
        {
            const size_t half = count >> 1;
            if (v[first + half] < key)
            {
                first = first + half + 1;
                count = count - 1 - half;
            }
            else
                count = half;
        }
        return first;
    }

    // append `id` unless the search finds it: the insertion test
    void appendIfAbsent(std::vector<CombatHud::ObjectId> &v, CombatHud::ObjectId id)
    {
        const size_t at = lowerBound(v, id);
        if (at == v.size() || id < v[at])
            v.push_back(id);
    }

    const UIColor kLookAtColor(0, 255, 0, 255);
    const UIColor kCombatColor(255, 0, 0, 255);
    const UIColor kArrowTargetColor(0, 0x44, 0xff, 0xff);  // colour table entry 0xb (built)
    const UIColor kArrowCombatColor(0xff, 0xaa, 0, 0xff);  // colour table entry 0xc

}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// MyRenderer
// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAllTargetsNamespace::MyRenderer::MyRenderer(::SwgCuiAllTargets *owner)
: UIPage(),
  m_owner(owner),
  m_waypointArrows()
{
    SetName("SwgCuiAllTargetsMyRenderer");
    SetSize(owner->getPage().GetSize());                                        // the mediator page's size
    owner->getPage().AddChild(this);                                            // vtable +0x40
}

SwgCuiAllTargetsNamespace::MyRenderer::~MyRenderer()
{
    for (size_t i = 0; i < m_waypointArrows.size(); ++i)
        if (m_waypointArrows[i])
            m_waypointArrows[i]->Detach(nullptr);                               // vtable +0x14
    m_waypointArrows.clear();
}

void SwgCuiAllTargetsNamespace::MyRenderer::Render(UICanvas &canvas) const
{
    m_owner->updateTargets();                                                   // vtable +0x30 (slot 12)
    UIPage::Render(canvas);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiAllTargets
// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAllTargets::SwgCuiAllTargets(const char *mediatorName, UIPage &page)
: CuiMediator(mediatorName, page),
  m_statusByTarget(),
  m_statusPool(),
  m_sampleStatus(nullptr),
  m_statusMinWidth(0),
  m_statusMinHeight(0),
  m_statusSpanWidth(0),
  m_statusSpanHeight(0),
  m_sampleReticle(nullptr),
  m_reticleLookAt(nullptr),
  m_reticleCombat(nullptr),
  m_currentReticle(nullptr),
  m_sampleArrow(nullptr),
  m_sampleWaypointArrow(nullptr),
  m_arrowTarget(nullptr),
  m_arrowCombat(nullptr),
  m_damageTexts(),
  m_textDamageSample(nullptr),
  m_effectorFade(nullptr),
  m_effectorSize(nullptr),
  m_renderer(nullptr),
  m_isSpace(CombatHud::isSpace()),
  m_deltaTime(0.0f)
{
    // the renderer page: it is the first child added, and keeps one extra reference
    m_renderer = new SwgCuiAllTargetsNamespace::MyRenderer(this);
    m_renderer->Attach(nullptr);                                                // vtable +0x10

    getCodeDataObject(TUIPage, m_sampleStatus, "sampleStatus", false);          // type 0x19
    getCodeDataObject(TUIPage, m_sampleReticle, "sampleReticle", false);
    getCodeDataObject(TUIPage, m_sampleArrow, "sampleArrow", false);
    getCodeDataObject(TUIPage, m_sampleWaypointArrow, "sampleWaypointArrow", false);
    getCodeDataObject(TUIText, m_textDamageSample, "textDamageSample", false);  // type 0x23

    m_textDamageSample->SetVisible(false);                                      // vtable +0xb4
    m_textDamageSample->SetPreLocalized(true);
    m_textDamageSample->SetSize(m_textDamageSample->GetMinimumSize());          // vtable +0x78 with the widget at +0x9c
    // the damage number effectors (UIOpacityEffector, UISizeEffector): the number fades to opacity 0 at speed 1.0
    // while its size grows towards the sample's maximum size at (0, 100) pixels per second; addDamageText starts both on every new number
    // and removeFadedDamageTexts drops it once its opacity reached 0
    UIOpacityEffector *const fade = new UIOpacityEffector;
    fade->SetTargetOpacity(0.0f);
    fade->SetOpacitySpeed(1.0f);
    fade->Attach(nullptr);
    m_effectorFade = fade;
    UISizeEffector *const size = new UISizeEffector;
    size->SetTargetSize(m_textDamageSample->GetMaximumSize());
    size->SetSpeed(UISize(0, 100));
    size->Attach(nullptr);
    m_effectorSize = size;

    m_sampleStatus->SetVisible(false);
    m_sampleArrow->SetVisible(false);
    m_sampleWaypointArrow->SetVisible(false);
    m_sampleArrow->Center();
    m_sampleWaypointArrow->Center();                                            // centred again after the resize below

    // the status window size range: minimum size (+0x9c / +0xa0), and maximum (+0xa4 / +0xa8) minus minimum
    m_statusMinWidth = m_sampleStatus->GetMinimumSize().x;
    m_statusMinHeight = m_sampleStatus->GetMinimumSize().y;
    m_statusSpanWidth = m_sampleStatus->GetMaximumSize().x - m_statusMinWidth;
    m_statusSpanHeight = m_sampleStatus->GetMaximumSize().y - m_statusMinHeight;
    m_sampleReticle->SetVisible(false);

    // the look-at reticle (green) and the combat reticle (red): two clones of the sample reticle page, each wrapped by a SwgCuiReticle
    UIPage *lookAtPage = static_cast<UIPage *>(m_sampleReticle->DuplicateObject());   // vtable +0x6c
    getPage().AddChild(lookAtPage);
    lookAtPage->Link();
    lookAtPage->SetColor(kLookAtColor, false);
    lookAtPage->SetName("lookAt");
    m_reticleLookAt = CombatHud::createReticle(*lookAtPage);
    if (m_reticleLookAt)
    {
        m_reticleLookAt->fetch();
        m_reticleLookAt->deactivate();
    }
    m_currentReticle = m_reticleLookAt;

    UIPage *combatPage = static_cast<UIPage *>(m_sampleReticle->DuplicateObject());
    getPage().AddChild(combatPage);
    combatPage->Link();
    combatPage->SetColor(kCombatColor, false);
    combatPage->SetName("combat");
    m_reticleCombat = CombatHud::createReticle(*combatPage);
    if (m_reticleCombat)
    {
        m_reticleCombat->fetch();
        m_reticleCombat->deactivate();
    }

    // the two off-screen arrows: clones of the sample arrow page, square, the combat one half again as large
    m_arrowTarget = static_cast<UIPage *>(m_sampleArrow->DuplicateObject());
    m_arrowTarget->SetColor(kArrowTargetColor, false);
    m_arrowTarget->SetName("arrowTarget");
    m_arrowTarget->SetSize(UISize(m_arrowTarget->GetSize().y, m_arrowTarget->GetSize().y));
    getPage().AddChild(m_arrowTarget);
    m_arrowTarget->Link();
    m_arrowTarget->Center();
    m_arrowTarget->SetVisible(true);
    m_arrowTarget->SetEnabled(false);

    m_arrowCombat = static_cast<UIPage *>(m_sampleArrow->DuplicateObject());
    m_arrowCombat->SetColor(kArrowCombatColor, false);
    m_arrowCombat->SetName("arrowCombat");
    const int combatArrowSize = (m_arrowCombat->GetSize().y * 3) / 2;
    m_arrowCombat->SetSize(UISize(combatArrowSize, combatArrowSize));
    getPage().AddChild(m_arrowCombat);
    m_arrowCombat->Link();
    m_arrowCombat->Center();
    m_arrowCombat->SetVisible(true);
    m_arrowCombat->SetEnabled(false);

    // the waypoint arrow sample is sized after the combat arrow plus 8 pixels
    m_sampleWaypointArrow->SetRotation(0.0f);                                   // +0x4c
    m_sampleWaypointArrow->SetMaximumSize(UISize(m_arrowCombat->GetSize().x + 8, m_arrowCombat->GetSize().y + 8));
    m_sampleWaypointArrow->SetSize(m_sampleWaypointArrow->GetMaximumSize());    // vtable +0x78 with the widget at +0xa4
    m_sampleWaypointArrow->Pack();                                              // vtable +0xec
    m_sampleWaypointArrow->Center();
}

SwgCuiAllTargets::~SwgCuiAllTargets()
{
    if (m_renderer)
        m_renderer->Detach(nullptr);                                            // vtable +0x14
    m_renderer = nullptr;

    for (size_t i = 0; i < m_statusPool.size(); ++i)
        if (m_statusPool[i] && m_statusPool[i]->getMediator())
            m_statusPool[i]->getMediator()->release();
    m_statusPool.clear();

    for (StatusMap::iterator it = m_statusByTarget.begin(); it != m_statusByTarget.end(); ++it)
    {
        CuiMediator *const status = it->second->getMediator();
        getPage().RemoveChild(&status->getPage());                              // vtable +0x44
        status->release();
    }
    m_statusByTarget.clear();

    m_sampleReticle = nullptr;
    m_sampleStatus = nullptr;
    if (m_reticleLookAt)
    {
        getPage().RemoveChild(&m_reticleLookAt->getPage());
        m_reticleLookAt->release();
    }
    if (m_reticleCombat)
    {
        getPage().RemoveChild(&m_reticleCombat->getPage());
        m_reticleCombat->release();
    }
    m_reticleLookAt = nullptr;
    m_reticleCombat = nullptr;

    for (size_t i = 0; i < m_damageTexts.size(); ++i)
        m_damageTexts[i]->Detach(nullptr);                                      // vtable +0x14
    m_damageTexts.clear();
    if (m_effectorFade)
        m_effectorFade->Detach(nullptr);
    if (m_effectorSize)
        m_effectorSize->Detach(nullptr);
    m_effectorFade = nullptr;
    m_effectorSize = nullptr;
    m_currentReticle = nullptr;
    m_textDamageSample = nullptr;
    m_arrowTarget = nullptr;
    m_arrowCombat = nullptr;
}

void SwgCuiAllTargets::update(float deltaTimeSecs)
{
    m_deltaTime = deltaTimeSecs;
    CuiMediator::update(deltaTimeSecs);
}

void SwgCuiAllTargets::performActivate()
{
    setIsUpdating(true);
}

void SwgCuiAllTargets::performDeactivate()
{
    hideOrDeactivateStatuses(false);
    setIsUpdating(false);
    if (m_reticleLookAt)
        m_reticleLookAt->deactivate();
    if (m_reticleCombat)
        m_reticleCombat->deactivate();
}

void SwgCuiAllTargets::updateTargets()
{
    CombatHud::CameraFrame camera;
    if (!CombatHud::getTargetingCamera(camera) || !camera.valid)
        return;
    drawTargets(camera);
    getPage().MoveChild(m_renderer, UIBaseObject::Bottom);                      // vtable +100 with 3
}

void SwgCuiAllTargets::hideOrDeactivateStatuses(bool hideOnly)
{
    for (StatusMap::iterator it = m_statusByTarget.begin(); it != m_statusByTarget.end(); ++it)
    {
        CuiMediator *const status = it->second->getMediator();
        if (!hideOnly)
            status->deactivate();
        else
            status->getPage().SetVisible(false);                                // vtable +0xb4
    }
}

void SwgCuiAllTargets::reclaimInactiveStatuses()
{
    for (StatusMap::iterator it = m_statusByTarget.begin(); it != m_statusByTarget.end();)
    {
        CombatHud::TargetStatusPanel *const status = it->second;
        if (!status->getMediator()->hasState(CuiMediator::MS_active))
        {
            m_statusPool.push_back(status);
            m_statusByTarget.erase(it++);
        }
        else
            ++it;
    }
}

CombatHud::TargetStatusPanel *SwgCuiAllTargets::getOrCreateStatus(CombatHud::ObjectId id)
{
    CombatHud::TargetStatusPanel *status = nullptr;
    StatusMap::iterator found = m_statusByTarget.find(id);
    if (found != m_statusByTarget.end())
        status = found->second;
    else
    {
        bool reused = false;
        while (!m_statusPool.empty() && !reused)
        {
            status = m_statusPool.back();
            m_statusPool.pop_back();
            CuiMediator *const mediator = status->getMediator();
            if (mediator->getPage().GetParent() == nullptr)
            {
                if (mediator->getRefCount() == 1)
                    mediator->release();
            }
            else
                reused = true;
        }
        if (!reused)
        {
            UIPage *const page = static_cast<UIPage *>(m_sampleStatus->DuplicateObject());     // vtable +0x6c
            getPage().AddChild(page);                                           // vtable +0x40
            page->Link();                                                       // vtable +0x68
            status = CombatHud::createStatusPanel(m_isSpace, *page);
            if (status && status->getMediator())
                status->getMediator()->fetch();
        }
        if (status)
            m_statusByTarget[id] = status;
    }
    if (status)
    {
        status->setTarget(id);                                                  // vtable +0x34
        status->getMediator()->activate(nullptr);
    }
    return status;
}

void SwgCuiAllTargets::setCurrentReticle(CuiMediator *reticle)
{
    if (m_currentReticle != reticle && reticle)
    {
        getPage().MoveChild(&reticle->getPage(), UIBaseObject::Up);             // vtable +100 with 0
        m_currentReticle = reticle;
    }
}

void SwgCuiAllTargets::removeFadedDamageTexts()
{
    bool removed = false;
    for (size_t i = 0; i < m_damageTexts.size(); ++i)
    {
        UIText *const text = m_damageTexts[i];
        const float opacity = text->GetOpacity();
        if ((opacity < 0.0f) != (opacity == 0.0f))
        {
            getPage().RemoveChild(text);                                        // vtable +0x44
            text->Detach(nullptr);                                              // vtable +0x14
            m_damageTexts[i] = nullptr;
            removed = true;
        }
    }
    if (removed)
        m_damageTexts.erase(std::remove(m_damageTexts.begin(), m_damageTexts.end(), static_cast<UIText *>(nullptr)), m_damageTexts.end());
}

void SwgCuiAllTargets::addDamageText(const UIPoint &point, bool anchorLeft, int health, int action, int mind)
{
    const UIColor color = AllTargetsMath::damageColor(health, action, mind);

    UIText *const text = static_cast<UIText *>(m_textDamageSample->DuplicateObject());     // vtable +0x6c
    UIString digits;
    UIUtils::FormatLong(digits, health + action + mind);
    text->SetTextColor(color);
    text->SetLocalText(digits);
    text->SetVisible(true);

    int x = point.x;
    int y = point.y;
    if (!anchorLeft)
        x -= text->GetSize().x;
    const UISize &pageSize = getPage().GetSize();
    if (x > text->GetSize().x + pageSize.x)
        x = pageSize.x - text->GetSize().x;
    if (y > pageSize.y + text->GetSize().y)
        y = pageSize.y - text->GetSize().y;
    if (!(x > 0))
        x = 0;
    if (!(y > 0))
        y = 0;
    text->SetLocation(UIPoint(x, y), false);

    text->Attach(nullptr);                                                      // vtable +0x10
    getPage().AddChild(text);                                                   // vtable +0x40
    getPage().MoveChild(text, UIBaseObject::Top);                               // vtable +100 with 2
    text->Link();                                                               // vtable +0x68
    text->ExecuteEffector(*m_effectorSize);
    text->ExecuteEffector(*m_effectorFade);
    m_damageTexts.push_back(text);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the per-frame work
// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAllTargets::drawTargets(const CombatHud::CameraFrame &camera)
{
    hideOrDeactivateStatuses(true);

    int centerX = 0;
    int centerY = 0;
    CombatHud::getTargetScreenCenter(centerX, centerY);
    getPage().SetLocation(UIPoint(centerX, centerY), true);

    if (!CombatHud::hasPlayerCreature())
        return;

    const CombatHud::ObjectId playerId = CombatHud::getPlayerCreatureId();
    const CombatHud::ObjectId lookAt = CombatHud::getPlayerLookAtTarget();      // +0x598
    const CombatHud::ObjectId defender = CombatHud::getPlayerPrimaryDefender(); // +0x2fc / +0x300, invalid when empty

    s_targets.clear();
    s_statusByDistance.clear();

    const float cameraPosition[3] = { camera.matrix[0][3], camera.matrix[1][3], camera.matrix[2][3] };
    const float range = CombatHud::getTargetingRange();

    // every object around the camera, ordered so the look-at and the primary defender are only added when the scan did not find them.  The original sorts
    // the Object pointers (with pointer compares); the seam hands out network ids, so this order (and with it which pooled window a
    // target gets, and the order of windows at equal distance) can differ from the original's, while the set of targets is the same.
    CombatHud::findObjectsInSphere(cameraPosition, range, s_targets);
    std::sort(s_targets.begin(), s_targets.end());
    if (lookAt != CombatHud::InvalidObjectId)
    {
        const CombatHud::ObjectFacts facts = CombatHud::getObjectFacts(lookAt);
        if (facts.exists && facts.isTangible)
            appendIfAbsent(s_targets, lookAt);
    }
    if (defender != CombatHud::InvalidObjectId && defender != lookAt)
    {
        const CombatHud::ObjectFacts facts = CombatHud::getObjectFacts(defender);
        if (facts.exists && facts.isTangible)
            appendIfAbsent(s_targets, defender);
    }

    float playerPosition[3];
    CombatHud::getPlayerPosition(playerPosition);

    for (size_t index = 0; index < s_targets.size(); ++index)
    {
        const CombatHud::TargetCandidate candidate = CombatHud::getTargetCandidate(s_targets[index]);
        if (!candidate.facts.exists || !candidate.facts.isTangible)
            continue;
        const CombatHud::ObjectId id = candidate.id;
        if (id == playerId)
            continue;
        if (!candidate.inVisibleCell)
            continue;
        if (candidate.facts.invulnerable)                                       // condition bit 8
            continue;
        if (!candidate.facts.isCreature)
        {
            if (!candidate.facts.hasMaxHitPoints)
                continue;
        }
        else if (candidate.facts.isDead)                                        // posture 14
            continue;

        const bool isTarget = id == defender || id == lookAt;
        if (!isTarget && candidate.primaryDefender != playerId)                 // somebody else's fight: only those attacking the player
            continue;

        if (!(lookAt == id || defender == id || CombatHud::isTargetSeenFromCamera(id)))
            continue;
        int screenX = 0;
        int screenY = 0;
        if (!CombatHud::projectTargetToScreen(id, screenX, screenY))
            continue;

        CombatHud::TargetStatusPanel *const panel = getOrCreateStatus(id);
        if (!panel)
            continue;
        CuiMediator *const status = panel->getMediator();
        UIPage &statusPage = status->getPage();
        status->activate(nullptr);                                              // the original activates again here

        // squared distance to the camera, the size and the fade
        const float candidatePosition[3] = { candidate.position[0], candidate.position[1], candidate.position[2] };
        const float distanceSquared = AllTargetsMath::distanceSquared(candidatePosition, cameraPosition);
        const AllTargetsMath::StatusLayout layout = AllTargetsMath::statusLayout(distanceSquared, range, m_statusMinWidth, m_statusMinHeight, m_statusSpanWidth, m_statusSpanHeight);

        const int textHeight = CombatHud::getTargetTextHeight(id);
        statusPage.SetSize(UISize(layout.width, layout.height));
        statusPage.SetLocation(screenX - statusPage.GetSize().x / 2, (screenY - statusPage.GetSize().y) + textHeight, false);
        statusPage.SetOpacity(layout.opacity);
        CombatHud::setTargetTextHeight(id, textHeight - statusPage.GetSize().y);

        // the accuracy readout: only on the look-at / combat target that can be attacked
        UIBaseObject *const accuracyObject = statusPage.GetChild("accuracy");   // vtable +0x4c
        if (accuracyObject && accuracyObject->IsA(TUIWidget))
        {
            UIWidget *const accuracy = static_cast<UIWidget *>(accuracyObject);
            if (!candidate.attackable || !isTarget)
                accuracy->SetVisible(false);
            else
            {
                accuracy->SetVisible(true);
                UIBaseObject *const textObject = accuracy->GetChild("text");
                UIText *const text = textObject && textObject->IsA(TUIText) ? static_cast<UIText *>(textObject) : nullptr;
                if (text)
                {
                    const float distance = std::sqrt(AllTargetsMath::distanceSquared(playerPosition, candidatePosition)) - candidate.radius;       // fsqrt
                    float percent = 0.0f;
                    if (!CombatHud::getTargetAccuracy(id, distance, percent))
                        text->SetLocalText(UIUnicode::narrowToWide("\\#ff0000---"));
                    else
                    {
                        // fld percent; fsub (0.5f); fmul (100.0f); __ftol -- the estimate is shown
                        // relative to an even chance, in percent, truncated toward zero.  Both operations round to float (24 bit x87).
                        // The original format string is "%+d%": the lone trailing percent sign prints nothing.
                        const float relative = percent - 0.5f;
                        const float scaled = relative * 100.0f;
                        char digits[64];
                        _snprintf(digits, sizeof(digits), "%+d", static_cast<int>(scaled));
                        digits[sizeof(digits) - 1] = 0;
                        text->SetLocalText(UIUnicode::narrowToWide(digits));
                    }
                }
            }
        }

        s_statusByDistance.insert(std::make_pair(distanceSquared, panel));
        getPage().RemoveChild(&statusPage);                                     // vtable +0x44 (re-added in distance order below)
        status->activate(nullptr);
        statusPage.SetVisible(true);
    }

    // the windows nobody drew are switched off
    for (StatusMap::iterator it = m_statusByTarget.begin(); it != m_statusByTarget.end(); ++it)
        if (!it->second->getMediator()->getPage().IsVisible())
            it->second->getMediator()->deactivate();

    // re-add the visible windows nearest first and run their update
    for (std::multimap<float, CombatHud::TargetStatusPanel *>::iterator it = s_statusByDistance.begin(); it != s_statusByDistance.end(); ++it)
    {
        CuiMediator *const status = it->second->getMediator();
        getPage().AddChild(&status->getPage());                                 // vtable +0x40
        status->update(m_deltaTime);                                            // vtable +0x10
    }

    reclaimInactiveStatuses();

    // the two off-screen arrows
    for (int which = 0; which < 2; ++which)
    {
        const CombatHud::ObjectId id = which == 0 ? lookAt : defender;
        UIPage *const arrow = which == 0 ? m_arrowTarget : m_arrowCombat;
        float center[3];
        float radius = 0.0f;
        bool onScreen = false;
        if (CombatHud::getTargetSphere(id, center, radius))
        {
            if (radius < 0.0f)
                WarningStrictFatal("Sphere has negative radius!");             // the inlined Sphere constructor check
            onScreen = CombatHud::isSphereInView(center, radius);
            if (!onScreen || 0.0f < arrow->GetOpacity())
                arrow->SetRotation(AllTargetsMath::arrowRotation(CombatHud::isSpace(), camera, center));      // asked every frame
            arrow->SetEnabled(!onScreen);
        }
        else
            arrow->SetEnabled(false);
    }

    drawWaypointArrows(camera);
    removeFadedDamageTexts();
}

void SwgCuiAllTargets::drawWaypointArrows(const CombatHud::CameraFrame &camera)
{
    std::vector<UIPage *> &arrows = m_renderer->getWaypointArrows();
    if (!CombatHud::getShowWaypointArrows())
    {
        for (size_t i = 0; i < arrows.size(); ++i)
        {
            if (!arrows[i])
                continue;
            m_renderer->RemoveChild(arrows[i]);
            arrows[i]->Detach(nullptr);
        }
        arrows.clear();
        return;
    }

    std::vector<CombatHud::WaypointInfo> waypoints;
    CombatHud::getWaypoints(waypoints);
    const size_t count = waypoints.size();
    if (arrows.size() < count)
        arrows.resize(count, nullptr);
    else if (count < arrows.size())
    {
        for (size_t i = count; i < arrows.size(); ++i)
        {
            if (!arrows[i])
                continue;
            m_renderer->RemoveChild(arrows[i]);
            arrows[i]->Detach(nullptr);
        }
        arrows.resize(count);
    }

    for (size_t i = 0; i < count; ++i)
    {
        const CombatHud::WaypointInfo &waypoint = waypoints[i];
        if (!waypoint.present)
            continue;
        if (!arrows[i])
        {
            UIPage *const arrow = static_cast<UIPage *>(m_sampleWaypointArrow->DuplicateObject());     // vtable +0x6c
            arrows[i] = arrow;
            arrow->Attach(nullptr);
            m_renderer->AddChild(arrow);                                        // vtable +0x40 on the renderer
            arrow->Link();
            arrow->SetName("waypoint");
            arrow->Center();
            arrow->SetVisible(false);
        }
        UIPage *const arrow = arrows[i];
        if (!waypoint.hasPlanetRecord)
        {
            arrow->SetVisible(false);
            continue;
        }
        float cameraSpace[3];
        AllTargetsMath::cameraSpace(camera, waypoint.position, cameraSpace);
        const bool inView = worldToScreen(cameraSpace, camera, waypoint.planetIsWorld);        // vtable +0x34
        arrow->SetColor(AllTargetsMath::toUiColor(AllTargetsMath::ArgbVector{ waypoint.colorArgb[0], waypoint.colorArgb[1], waypoint.colorArgb[2], waypoint.colorArgb[3] }), false);
        if (!inView || 0.0f < arrow->GetOpacity())
        {
            if (CombatHud::isSpace())                                           // every frame
            {
                AllTargetsMath::normalize(cameraSpace);
                arrow->SetRotation(static_cast<float>(std::atan2(static_cast<double>(cameraSpace[0]), static_cast<double>(cameraSpace[1])) / static_cast<double>(AllTargetsMath::twoPi())));
            }
            else
                arrow->SetRotation(AllTargetsMath::arrowRotation(false, camera, waypoint.position));
        }
        arrow->SetVisible(true);
        arrow->SetEnabled(!inView);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiAllTargetsGround
// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAllTargetsGround::SwgCuiAllTargetsGround(UIPage &page)
: SwgCuiAllTargets("SwgCuiAllTargetsGround", page)
{
}

SwgCuiAllTargetsGround::~SwgCuiAllTargetsGround()
{
}

bool SwgCuiAllTargetsGround::worldToScreen(float cameraSpace[3], const CombatHud::CameraFrame &, bool planetIsWorld)
{
    if (!planetIsWorld)                                                         // on the cell, null cells answer no
        return false;
    std::vector<CombatHud::ClipPlane> planes;
    CombatHud::getCameraClipPlanes(planes);                                     // camera object +0x170
    return AllTargetsMath::pointInsideClipPlanes(planes, cameraSpace);
}
