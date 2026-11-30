// UIEffectorStepper.h -- the pixel-per-second stepping state shared by UILocationEffector, UIScrollLocationEffector and UISizeEffector.
#ifndef SWG_CLIENT_UI_UIEFFECTORSTEPPER_H
#define SWG_CLIENT_UI_UIEFFECTORSTEPPER_H

#include "UITypes.h"

#include <cfloat>
#include <cmath>

struct UIEffectorStepper
{
    UIEffectorStepper() : change(0, 0), verticalTime(0.0f), verticalTimePerPixel(FLT_MAX), horizontalTime(0.0f), horizontalTimePerPixel(FLT_MAX) {}

    UIPoint change;                  // +54 (the pixels to move at the current notification)
    float verticalTime;              // +5c
    float verticalTimePerPixel;      // +60
    float horizontalTime;            // +64
    float horizontalTimePerPixel;    // +68

    // CalculateHeartbeatSkips: seconds per pixel from the speed (pixels per second); a speed of 0 or less never moves that axis
    void calculate(const UIPoint &speed)
    {
        horizontalTimePerPixel = speed.x > 0 ? 1.0f / static_cast<float>(speed.x) : FLT_MAX;
        verticalTimePerPixel = speed.y > 0 ? 1.0f / static_cast<float>(speed.y) : FLT_MAX;
    }

    // Notify: one clock notification is one 1/60 s heartbeat
    void notify()
    {
        const float heartbeat = 0.016666668f;
        horizontalTime += heartbeat;
        verticalTime += heartbeat;
        change.x = static_cast<UIScalar>(std::floor(horizontalTime / horizontalTimePerPixel));
        horizontalTime -= static_cast<float>(change.x) * horizontalTimePerPixel;
        change.y = static_cast<UIScalar>(std::floor(verticalTime / verticalTimePerPixel));
        verticalTime -= static_cast<float>(change.y) * verticalTimePerPixel;
    }

    // One axis of Effect: move `value` towards `target` by `amount`; true = not there yet (Continue). A value already at the target is moved back by
    // `amount` (sic: the original takes the "else" branch for equal values) and counts as Continue unless that overshoots.
    static bool stepAxis(UIScalar &value, UIScalar target, UIScalar amount)
    {
        if (value < target)
        {
            value += amount;
            if (value > target)
            {
                value = target;
                return false;
            }
            return true;
        }
        value -= amount;
        if (value < target)
        {
            value = target;
            return false;
        }
        return true;
    }
};

#endif
