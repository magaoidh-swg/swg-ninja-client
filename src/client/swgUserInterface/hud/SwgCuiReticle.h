// SwgCuiReticle.h -- the ground targeting reticle: a bracket page ("in" / "out") with a percentage text that SwgCuiAllTargets places over its look-at target and its
// combat target.
//
// updateReticle(player, camera, target) -> float: the camera space depth of the target's aim point, 0.0 when the reticle is hidden:
//   * no target, or the target is contained in something (vtable +0x20 of the target is the container property, reads its watcher at +0x10): hide
//   * the aim point is the target's world position plus, for a skeletal creature with a "spine3" (or else "head") joint, the joint position rotated by the target's
//     transform, otherwise the target's appearance center offset
//   * the aim point goes through the camera (into camera space, projectInCameraSpace with clipping); off screen: hide
//   * on screen: activate when not active, size the mediator page to its maximum size, the text is the "%d%%" format with the value 0 (the original
//     pushes the constant 0: the reticle shows "0%"), and the page is centred on the projected point (x, y truncated by __ftol, minus half the page size).
// The original also calls the targeting range, distance and target radius functions there, but only pushes and pops the x87 stack; their results
// are dropped and they have no side effects, so they are not reproduced.
// The seams to the world (the target's container / joint / appearance, the camera projection) are the Services below; the application binds them (see
// CuiCombatBindings in src/client/cuiGame/combat).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIRETICLE_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIRETICLE_H

#include "CuiMediator.h"

#include <functional>

class UIPage;
class UIText;

class SwgCuiReticle : public CuiMediator
{
public:
    typedef const void *ObjectHandle;

    struct Services
    {
        // the target is contained in something (vtable +0x20 of the target)
        std::function<bool(ObjectHandle target)> isTargetContained;
        // the world position of the aim point: out[3]
        std::function<void(ObjectHandle target, float out[3])> getAimPoint;
        // transforms the aim point into the camera's space and calls Camera::projectInCameraSpace(clip = true): the screen x, y and the depth z
        std::function<bool(ObjectHandle camera, const float world[3], float &x, float &y, float &z)> project;
    };
    static Services &services();                 // process wide; filled by the application / tests
    static void resetServices();

    explicit SwgCuiReticle(UIPage &page);

    // `player` is the creature whose position the (discarded) range calls read; it is only part of the original's signature.
    float updateReticle(ObjectHandle player, ObjectHandle camera, ObjectHandle target);
    // the rotation of the "out" page while it is visible, else of the "in" page
    void setRotation(float rotation);

    UIPage *getOutPage() const { return m_out; }
    UIPage *getInPage() const { return m_in; }
    UIText *getText() const { return m_text; }
    int getInSpanWidth() const { return m_inSpanWidth; }
    int getInSpanHeight() const { return m_inSpanHeight; }
    int getPageSpanWidth() const { return m_pageSpanWidth; }
    int getPageSpanHeight() const { return m_pageSpanHeight; }

protected:
    virtual ~SwgCuiReticle();
    virtual void performDeactivate();

private:
    SwgCuiReticle();
    SwgCuiReticle(const SwgCuiReticle &);
    SwgCuiReticle &operator=(const SwgCuiReticle &);

    UIPage *m_out;          // +84
    UIPage *m_in;           // +88
    int m_inSpanWidth;      // +8c
    int m_inSpanHeight;     // +90
    int m_pageSpanWidth;    // +94
    int m_pageSpanHeight;   // +98
    UIText *m_text;         // +9c
};

#endif
