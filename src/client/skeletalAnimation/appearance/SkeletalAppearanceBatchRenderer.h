// SkeletalAppearanceBatchRenderer.h -- the interface SkeletalAppearance2::render hands a batched appearance to.  FullGeometrySkeletalAppearanceBatchRenderer::getInstance
// returns the one instance; render then calls its addAppearance (vtable slot 1).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCEBATCHRENDERER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCEBATCHRENDERER_H
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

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

SWG_ORIGINAL_LAYOUT(sizeof(SkeletalAppearanceBatchRenderer) == 4, "SkeletalAppearanceBatchRenderer is the vptr only");

#endif
