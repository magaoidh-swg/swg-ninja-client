// SwgCuiAllTargets.h -- the target brackets: a status window above every creature in range that fights the player or that the player looks at, the "look at" and
// "combat" reticles, the two off-screen arrows pointing at the look-at / combat target, the waypoint arrows and the floating damage numbers.
//
// The 2005 object is 0xdc bytes: CuiMediator (0x84) | +84 status map (CachedNetworkId -> status mediator) | +88 pool of unused status mediators | +8c UIPage *sampleStatus |
// +90 int statusMinWidth | +94 int statusMinHeight | +98 int statusSpanWidth | +9c int statusSpanHeight | +a0 UIPage *sampleReticle | +a4 CuiMediator *reticleLookAt |
// +a8 CuiMediator *reticleCombat | +ac CuiMediator *currentReticle | +b0 UIPage *sampleArrow | +b4 UIPage *sampleWaypointArrow | +b8 UIPage *arrowTarget | +bc UIPage *arrowCombat |
// c0 vector<UIText *> damage numbers | +c4 UIText *textDamageSample | +c8 UIOpacityEffector *effectorFade / +cc UISizeEffector *effectorSize (the damage number fade and grow effectors) | +d0 MyRenderer * | +d4 bool isSpace | +d8 float deltaTime.  The map and the pool are STL containers here instead of the STLport nodes.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUIALLTARGETS_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUIALLTARGETS_H

#include "CombatHudHost.h"
#include "CuiMediator.h"
#include "UIPage.h"

#include <map>
#include <vector>

class UIEffector;
class UIText;
class SwgCuiAllTargets;

namespace SwgCuiAllTargetsNamespace
{
    // The page that drives the per-frame update: its Render calls SwgCuiAllTargets::updateTargets (vtable slot 12) and then renders the page.  It holds the waypoint
    // arrows.  sizeof 0x130: UIPage (0x128) | +128 SwgCuiAllTargets *owner | +12c vector<UIPage *> *waypointArrows.  Clone answers nothing.
    class MyRenderer : public UIPage
    {
    public:
        explicit MyRenderer(::SwgCuiAllTargets *owner);
        virtual UIBaseObject *Clone() const { return nullptr; }
        virtual void Render(UICanvas &canvas) const;

        std::vector<UIPage *> &getWaypointArrows() { return m_waypointArrows; }

    protected:
        virtual ~MyRenderer();

    private:
        ::SwgCuiAllTargets *m_owner;                                           // +128
        std::vector<UIPage *> m_waypointArrows;                                // +12c
    };
}

class SwgCuiAllTargets : public CuiMediator
{
public:
    typedef std::map<CombatHud::ObjectId, CombatHud::TargetStatusPanel *> StatusMap;

    // construction -
    SwgCuiAllTargets(const char *mediatorName, UIPage &page);

    // ---- CuiMediator ------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);                                  // slot 4 (remembers the frame time, then CuiMediator::update)

    // ---- vtable slots 12 / 13 -----------------------------------------------------------------------------------------------------------------------
    virtual void updateTargets();
    // slot 13 (pure in the base): is the camera space point `cameraSpace` inside the view?  The ground screen answers through the camera's clip planes, only when the
    // waypoint's planet cell is the world cell.  the point is not const -- the space screen pulls a point beyond the far plane in, in place, and
    // the caller goes on with the pulled-in point (normalises the same buffer).
    virtual bool worldToScreen(float cameraSpace[3], const CombatHud::CameraFrame &camera, bool planetIsWorld) = 0;

    // ---- the per-frame work -------------------------------------------------------------------------------------------------------------------------
    void drawTargets(const CombatHud::CameraFrame &camera);
    CombatHud::TargetStatusPanel *getOrCreateStatus(CombatHud::ObjectId id);
    void hideOrDeactivateStatuses(bool hideOnly);
    void reclaimInactiveStatuses();
    void removeFadedDamageTexts();
    void setCurrentReticle(CuiMediator *reticle);
    // a damage number at `point`; `anchorLeft` keeps the point as the left edge, otherwise the number is right aligned to it.  The colour comes from the
    // three damage amounts (health, action, mind), the text is their sum.
    void addDamageText(const UIPoint &point, bool anchorLeft, int health, int action, int mind);

    // ---- inspection (tests) ---------------------------------------------------------------------------------------------------------------------
    const StatusMap &getStatusMap() const { return m_statusByTarget; }
    const std::vector<CombatHud::TargetStatusPanel *> &getStatusPool() const { return m_statusPool; }
    const std::vector<UIText *> &getDamageTexts() const { return m_damageTexts; }
    SwgCuiAllTargetsNamespace::MyRenderer *getRenderer() const { return m_renderer; }
    UIPage *getArrowTarget() const { return m_arrowTarget; }
    UIPage *getArrowCombat() const { return m_arrowCombat; }
    CuiMediator *getReticleLookAt() const { return m_reticleLookAt; }
    CuiMediator *getReticleCombat() const { return m_reticleCombat; }
    CuiMediator *getCurrentReticle() const { return m_currentReticle; }
    UIPage *getSampleStatus() const { return m_sampleStatus; }
    bool getIsSpace() const { return m_isSpace; }
    float getDeltaTime() const { return m_deltaTime; }
    int getStatusMinWidth() const { return m_statusMinWidth; }
    int getStatusMinHeight() const { return m_statusMinHeight; }
    int getStatusSpanWidth() const { return m_statusSpanWidth; }
    int getStatusSpanHeight() const { return m_statusSpanHeight; }

protected:
    virtual ~SwgCuiAllTargets();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAllTargets();
    SwgCuiAllTargets(const SwgCuiAllTargets &);
    SwgCuiAllTargets &operator=(const SwgCuiAllTargets &);

    void drawWaypointArrows(const CombatHud::CameraFrame &camera);

    StatusMap m_statusByTarget;                                                // +84
    std::vector<CombatHud::TargetStatusPanel *> m_statusPool;                  // +88
    UIPage *m_sampleStatus;                                                    // +8c
    int m_statusMinWidth;                                                      // +90 the sample's minimum size ..
    int m_statusMinHeight;                                                     // +94
    int m_statusSpanWidth;                                                     // +98 .. and maximum minus minimum
    int m_statusSpanHeight;                                                    // +9c
    UIPage *m_sampleReticle;                                                   // +a0
    CuiMediator *m_reticleLookAt;                                              // +a4
    CuiMediator *m_reticleCombat;                                              // +a8
    CuiMediator *m_currentReticle;                                             // +ac
    UIPage *m_sampleArrow;                                                     // +b0
    UIPage *m_sampleWaypointArrow;                                             // +b4
    UIPage *m_arrowTarget;                                                     // +b8
    UIPage *m_arrowCombat;                                                     // +bc
    std::vector<UIText *> m_damageTexts;                                       // +c0
    UIText *m_textDamageSample;                                                // +c4
    UIEffector *m_effectorFade;                                                // c8  UIOpacityEffector: target 0, speed 1.0
    UIEffector *m_effectorSize;                                                // cc  UISizeEffector: target = the sample's maximum size, speed (0, 100)
    SwgCuiAllTargetsNamespace::MyRenderer *m_renderer;                         // +d0
    bool m_isSpace;                                                            // +d4
    float m_deltaTime;                                                         // +d8
};

// The ground variant: the constructor only names the mediator and installs its vtable; worldToScreen is the clip plane test.
class SwgCuiAllTargetsGround : public SwgCuiAllTargets
{
public:
    explicit SwgCuiAllTargetsGround(UIPage &page);
    virtual bool worldToScreen(float cameraSpace[3], const CombatHud::CameraFrame &camera, bool planetIsWorld);

protected:
    virtual ~SwgCuiAllTargetsGround();
};

#endif
