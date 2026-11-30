// FlyTextRenderer.h -- the draw body of the fly text appearance (FadingTextAppearance::render): projects the text's owner, stacks it above the
// creature's name tags and hands the text to the text manager.
//
#ifndef SWG_CLIENT_CUIGAME_COMBAT_FLYTEXTRENDERER_H
#define SWG_CLIENT_CUIGAME_COMBAT_FLYTEXTRENDERER_H

#include "NetworkId.h"

#include <functional>

class FadingTextAppearance;

namespace FlyTextRenderer
{
    struct Services
    {
        // the attached object's id is on the CuiManager hide list (damage numbers a player chose to hide); not bound: nothing is hidden
        std::function<bool(const NetworkId &attachedTo)> isHidden;
    };
    Services &services();
    void reset();

    // the body of FadingTextAppearance::render after the enable flag
    void render(const FadingTextAppearance &text);

    // FadingTextAppearance::setRenderHook(&render)
    void install();
    // the number of times render() left because of a missing camera / owner (test hook)
    int getSkippedCount();
}

#endif
