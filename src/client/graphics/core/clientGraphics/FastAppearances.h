// FastAppearances.h -- new code, no counterpart in the original: cheaper appearance rendering and sorter draws, [ClientImprovements] fastAppearances
//
//
// With the switch on, two Gl_api calls of the sorter's draws are left out when they would hand the plugin exactly what it holds already:
//   * Graphics::setLights (Gl_api slot 58): ShaderPrimitiveSorter::setLights hands the plugin the light list of every node it draws
//     the same list again for nearly every node of a cell.  The plugin copies the pointers (setLights) and marks its lights dirty; the flag is never
//     cleared, and every draw selects and uploads the lights from that list.  A call with the same pointers in the same order therefore changes
//     nothing the plugin does.
//   * Graphics::setAlphaFadeOpacity: called for every node and once after each phase.  The plugin changes its state only
//     when `enabled` differs from its flag or `opacity != ` its stored opacity (a float compare); the call is left out exactly when both compare equal to the last
//     call that was made, which is then equal to the plugin's own values (they changed only on such a call).
// The memory is forgotten whenever the plugin is installed or removed (Graphics::installApi / remove) and when the switch changes.  The counters below count
// the calls made and left out on the improved path (for the measurement; RenderCpuStatistics writes them with SWG_W33_01_STATS).
#ifndef SWG_CLIENT_GRAPHICS_FASTAPPEARANCES_H
#define SWG_CLIENT_GRAPHICS_FASTAPPEARANCES_H

#include <cstddef>

class Light;

namespace FastAppearances
{
    // the graphics side of [ClientImprovements] fastAppearances (off until configured)
    bool isOn();
    void setOn(bool on);
    // the A/B windows of the measurement (SWG_W34_02_ALTERNATE, RenderCpuStatistics): on only when the last setOn turned it on (a measurement
    // variable never overrides fastAppearances=0 / enabled=0)
    void setOnForMeasurement(bool on);

    // the plugin's light list / alpha fade state is unknown from here on (a plugin was installed or removed)
    void forget();

    // the improved path of Graphics::setLights: true when the plugin already holds exactly these pointers in this order (the call is left out); otherwise the
    // list is remembered as the plugin's and false is returned (the call is made)
    bool lightsAlreadySet(const Light *const *lights, size_t count);

    // the improved path of Graphics::setAlphaFadeOpacity: true when the call would change nothing in the plugin (left out); otherwise remembered, false
    bool alphaFadeAlreadySet(bool enabled, float opacity);

    // the calls of the improved path since the switch was last set (made and left out)
    struct Statistics
    {
        unsigned lightCallsMade = 0;
        unsigned lightCallsSkipped = 0;
        unsigned alphaFadeCallsMade = 0;
        unsigned alphaFadeCallsSkipped = 0;
    };
    Statistics getStatistics();
}

#endif
