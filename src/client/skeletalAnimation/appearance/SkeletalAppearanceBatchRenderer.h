// SkeletalAppearanceBatchRenderer.h -- the interface SkeletalAppearance2::render hands a batched appearance to: FullGeometrySkeletalAppearanceBatchRenderer
// returns the one instance, then render calls its addAppearance (vtable slot 1).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCEBATCHRENDERER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCEBATCHRENDERER_H

class SkeletalAppearance2;

class SkeletalAppearanceBatchRenderer
{
public:
    SkeletalAppearanceBatchRenderer() {}
    virtual ~SkeletalAppearanceBatchRenderer() {}
    virtual void addAppearance(const SkeletalAppearance2 &appearance) = 0;          // slot 1 (_purecall)

private:
    SkeletalAppearanceBatchRenderer(const SkeletalAppearanceBatchRenderer &);
    SkeletalAppearanceBatchRenderer &operator=(const SkeletalAppearanceBatchRenderer &);
};

#if defined(_M_IX86)
static_assert(sizeof(SkeletalAppearanceBatchRenderer) == 4, "SkeletalAppearanceBatchRenderer is the vptr only");
#endif

#endif
