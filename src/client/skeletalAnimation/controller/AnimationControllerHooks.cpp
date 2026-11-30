// AnimationControllerHooks.cpp -- see AnimationControllerHooks.h.
#include "AnimationControllerHooks.h"
#include "Fatal.h"
#include <cstdio>
#include <set>
#include <string>

namespace
{
    AnimationControllerHooks::Hooks s_hooks;
    int s_unimplementedCalls = 0;
    std::set<std::string> s_reported;
}

void AnimationControllerHooks::setHooks(const Hooks &hooks) { s_hooks = hooks; }
void AnimationControllerHooks::clearHooks() { s_hooks = Hooks(); }
int  AnimationControllerHooks::getUnimplementedCallCount() { return s_unimplementedCalls; }

void AnimationControllerHooks::reportUnimplemented(const char *what, unsigned originalAddress)
{
    ++s_unimplementedCalls;
    char text[200];
    std::snprintf(text, sizeof(text), "UNIMPLEMENTED %s (original 0x%x)", what, originalAddress);
    if (s_reported.insert(text).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "%s\n", text);
}

SkeletalAppearance2 *AnimationControllerHooks::getSkeletonAppearance(const Skeleton &skeleton)
{
    if (s_hooks.getSkeletonAppearance)
        return s_hooks.getSkeletonAppearance(skeleton);
    reportUnimplemented("AnimationControllerHooks::getSkeletonAppearance (Skeleton::getSkeletalAppearance)", 0x7e7380);
    return nullptr;
}

Object *AnimationControllerHooks::getAppearanceOwner(const SkeletalAppearance2 &appearance)
{
    if (s_hooks.getAppearanceOwner)
        return s_hooks.getAppearanceOwner(appearance);
    reportUnimplemented("AnimationControllerHooks::getAppearanceOwner (SkeletalAppearance2 owner, +0xc)", 0x832a90);
    return nullptr;
}

Object *AnimationControllerHooks::getAppearanceTargetObject(const SkeletalAppearance2 &appearance)
{
    if (s_hooks.getAppearanceTargetObject)
        return s_hooks.getAppearanceTargetObject(appearance);
    reportUnimplemented("AnimationControllerHooks::getAppearanceTargetObject (SkeletalAppearance2 +0xd8)", 0x7ca380);
    return nullptr;
}

bool AnimationControllerHooks::getAppearanceTargetPosition_w(const SkeletalAppearance2 &appearance, Vector &position_w)
{
    if (s_hooks.getAppearanceTargetPosition_w)
        return s_hooks.getAppearanceTargetPosition_w(appearance, position_w);
    reportUnimplemented("AnimationControllerHooks::getAppearanceTargetPosition_w (SkeletalAppearance2 +0xdc / +0xe0)", 0x7d08e0);
    return false;
}

TransformAnimationResolver *AnimationControllerHooks::getAppearanceAnimationResolver(const SkeletalAppearance2 &appearance)
{
    if (s_hooks.getAppearanceAnimationResolver)
        return s_hooks.getAppearanceAnimationResolver(appearance);
    reportUnimplemented("AnimationControllerHooks::getAppearanceAnimationResolver (SkeletalAppearance2 +0x68)", 0x7c95d0);
    return nullptr;
}

const Vector *AnimationControllerHooks::getAppearanceDesiredVelocity(const SkeletalAppearance2 &appearance)
{
    if (s_hooks.getAppearanceDesiredVelocity)
        return s_hooks.getAppearanceDesiredVelocity(appearance);
    reportUnimplemented("AnimationControllerHooks::getAppearanceDesiredVelocity (SkeletalAppearance2 +0xcc)", 0x7ca210);
    return nullptr;
}

SkeletalAppearance2 *AnimationControllerHooks::getObjectSkeletalAppearance(Object &object)
{
    if (s_hooks.getObjectSkeletalAppearance)
        return s_hooks.getObjectSkeletalAppearance(object);
    reportUnimplemented("AnimationControllerHooks::getObjectSkeletalAppearance (dynamic_cast<SkeletalAppearance2 *>)", 0x131e6f1);
    return nullptr;
}

int AnimationControllerHooks::findAttachmentIndexByHardpoint(SkeletalAppearance2 &appearance, const CrcString &hardpointName)
{
    if (s_hooks.findAttachmentIndexByHardpoint)
        return s_hooks.findAttachmentIndexByHardpoint(appearance, hardpointName);
    reportUnimplemented("AnimationControllerHooks::findAttachmentIndexByHardpoint (SkeletalAppearance2::findAttachmentIndexByHardpoint)", 0x7c99d0);
    return -1;
}

void AnimationControllerHooks::hideAttachment(SkeletalAppearance2 &appearance, int attachmentIndex, bool hide)
{
    if (s_hooks.hideAttachment)
        s_hooks.hideAttachment(appearance, attachmentIndex, hide);
    else
        reportUnimplemented("AnimationControllerHooks::hideAttachment (SkeletalAppearance2::hideAttachment)", 0x7c9990);
}
