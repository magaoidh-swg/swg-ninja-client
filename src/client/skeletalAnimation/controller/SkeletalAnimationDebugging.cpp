// SkeletalAnimationDebugging.cpp -- see SkeletalAnimationDebugging.h.
#include "SkeletalAnimationDebugging.h"
#include "ExitChain.h"
#include "Object.h"
#include "Watcher.h"

namespace
{
    Watcher<Object> *s_focus = nullptr;
    bool s_installed = false;
}

void SkeletalAnimationDebugging::install()
{
    s_focus = new Watcher<Object>();
    s_installed = true;
    ExitChain::add(SkeletalAnimationDebugging::remove, "SkeletalAnimationDebugging");
}

void SkeletalAnimationDebugging::remove()
{
    delete s_focus;
    s_focus = nullptr;
    s_installed = false;
}

bool SkeletalAnimationDebugging::isInstalled() { return s_installed; }

void SkeletalAnimationDebugging::setFocusObject(Object *object)
{
    if (s_focus)
        *s_focus = object;
}

// the original dereferences the holder without a check
Object *SkeletalAnimationDebugging::getFocusObject()
{
    return s_focus ? s_focus->getPointer() : nullptr;
}
