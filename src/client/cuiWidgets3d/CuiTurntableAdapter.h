// CuiTurntableAdapter -- original Pre-CU.
// The 2005 implementation uses Clock::timeMs and UIClock notifications (unlike
// Objects stay owned by their creation screen.
#ifndef SWG_CUI_TURNTABLE_ADAPTER_H
#define SWG_CUI_TURNTABLE_ADAPTER_H
#include "UINotification.h"
#include <cstdint>
#include <vector>
class CuiWidget3dObjectListViewer;
class Light;
class Object;
class CuiTurntableAdapter : public UINotification
{
public:
    explicit CuiTurntableAdapter(CuiWidget3dObjectListViewer &viewer);
    ~CuiTurntableAdapter() override;
    void arrange();
    void turnTo(int index, bool playSound);
    void setBaseObjectRotation(float radians);
    void setAutoRotateObjects(bool enabled);
    void setSpacingModifier(float spacing) { m_spacingModifier = spacing; }
    void setTurnToFace(bool enabled) { m_turnToFace = enabled; }
    bool isTurning() const { return m_isTurning; }
    int getCurrentIndex() const { return m_currentIndex; }
    Object *getCurrentObject();
    Light &getSpotLight() { return *m_spotLight; }
    void Notify(UINotificationServer *, UIBaseObject *, Code) override;
    // A deterministic clock seam, defaulting to Clock::timeMs; no OS input.
    typedef int64_t (*TimeProvider)();
    static void setTimeProviderForTesting(TimeProvider provider);
private:
    friend struct TurntableDifferentialAccess;
    void getObjectVector(std::vector<Object *> &objects) const;
    void updateObjectRotations();
    CuiWidget3dObjectListViewer *m_viewer;
    std::vector<float> m_angles;
    bool m_isTurning;
    float m_baseObjectRotation;
    bool m_autoRotateObjects;
    int m_currentIndex;
    float m_previousAngle;
    Light *m_spotLight;
    uint32_t m_lastTime;
    float m_arrangementRadius;
    float m_appearanceRadius;
    float m_spacingModifier;
    bool m_turnToFace;
    CuiTurntableAdapter(const CuiTurntableAdapter &) = delete;
    CuiTurntableAdapter &operator=(const CuiTurntableAdapter &) = delete;
};
#endif
