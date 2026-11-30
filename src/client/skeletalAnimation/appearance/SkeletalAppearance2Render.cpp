// SkeletalAppearance2Render.cpp -- alter, render (the logic: level of detail, skinning mode, fade, batching decision, attachments) and collide of SkeletalAppearance2.
// See SkeletalAppearance2.h.  The drawing itself is the ShaderPrimitive's: this file only decides what is submitted.
#include "SkeletalAppearance2.h"

#include "AnimationEnvironment.h"
#include "clientGraphics/Camera.h"
#include "ConfigClientSkeletalAnimation.h"
#include "clientGraphics/Graphics.h"
#include "Object.h"
#include "Os.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/RenderCpuStatistics.h"   // the breakdown (measurement only)
#include "SkeletalAppearance2Internal.h"
#include "SkeletalAppearanceTemplate.h"
#include "Skeleton.h"
#include "TransformAnimationResolver.h"

#include <cfloat>

using namespace SkeletalAppearance2Internal;

// the extent is tested first, then every primitive of the display lod; `result.m_point` starts as the end point and moves to the nearest hit
bool SkeletalAppearance2::collide(const Vector &start_o, const Vector &end_o, const void *, void *collisionInfo) const
{
    CollisionInfo &result = *static_cast<CollisionInfo *>(collisionInfo);
    result.m_point = end_o;

    bool collided = false;
    if (m_boxExtent.intersect(start_o, end_o) && m_highestLoadedLod >= 0 && const_cast<SkeletalAppearance2 *>(this)->rebuildIfDirtyAndAvailable())
    {
        const ShaderPrimitiveVector &primitives = getDisplayLodShaderPrimitives();
        for (size_t i = 0; i < primitives.size(); ++i)
            if (primitives[i]->collide(start_o, result.m_point, result))
                collided = true;
    }
    return collided;
}

// collide with the default CollideParameters
bool SkeletalAppearance2::collideForceGeometryUpdate(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const
{
    return collide(start_o, end_o, nullptr, &result);
}

float SkeletalAppearance2::alter(float deltaTime)
{
    m_resolver->alter(deltaTime);

    if (m_fade != FS_notFading)
        handleFade(deltaTime);

    // the unload timer: x87 keeps the unrounded sum for the comparison, the stored value is the float
    const double sum = static_cast<double>(deltaTime) + static_cast<double>(m_unloadClock);
    m_unloadClock = static_cast<float>(sum);
    if (!(sum < static_cast<double>(m_unloadPeriod)))
    {
        m_unloadClock = 0.0f;
        m_unloadPeriod = nextUnloadTimeLimit();
        unloadUnusedResources();
    }

    return 0.0f;   // AlterResult::cms_alterNextFrame (fld)
}

void SkeletalAppearance2::render() const
{
    SkeletalAppearance2 *const self = const_cast<SkeletalAppearance2 *>(this);
    Object *const owner = self->getOwner();
    const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();

    if (m_borrowedResolver)
    {
        m_resolver->copyTransformsFrom(*m_borrowedResolver);
        m_borrowedResolver = nullptr;
    }

    // a global maximum detail level temporarily clamps the display lod
    int savedDisplayLod = -1;
    if (s_maximumDesiredDetailLevelEnabled && s_maximumDesiredDetailLevelIndex < m_shownLod)
    {
        savedDisplayLod = m_shownLod;
        m_shownLod = s_maximumDesiredDetailLevelIndex;
    }

    // the size of this appearance on the screen: the bounding sphere as seen by the camera
    RenderCpuStatistics::PartScope screenPart("sa2.screenFraction");
    float diameterFraction = FLT_MAX;
    const float radius = getSphere()->getRadius();
    const Vector center_w = owner->getAppearanceSphereCenter_w();
    const Vector center_c = camera.getTransform_o2w().rotateTranslate_p2l(center_w);
    float screenFraction;
    if (camera.computeRadiusInScreenSpace(center_c, radius, diameterFraction))
        screenFraction = static_cast<float>(static_cast<double>(s_twoOverScreenLength) * static_cast<double>(diameterFraction));
    else
        screenFraction = 1.17549435e-38f;   // 0x800000

    const float noRenderScreenFraction = ConfigClientSkeletalAnimation::getNoRenderScreenFraction();
    screenPart.finish();
    if (savedDisplayLod > 0)
        m_shownLod = savedDisplayLod;

    if (!(screenFraction <= noRenderScreenFraction))
    {
        const int previousDisplayLod = m_shownLod;
        {
            const RenderCpuStatistics::PartScope part("sa2.calculateDisplayLodIndex");
            m_shownLod = calculateDisplayLodIndex(screenFraction, previousDisplayLod);
        }
        if (m_shownLod < 0)
        {
            if (s_uiContextEnabled)
                m_shownLod = previousDisplayLod;
            return;
        }

        (*m_lodLastUsedFrame)[static_cast<size_t>(m_shownLod)] = getLodFrameNumber();   // (Os::getNumberOfUpdates unless fastAppearances is on)
        {
            const RenderCpuStatistics::PartScope part("sa2.updateExtentWithLod");
            updateExtentWithLod(m_boxExtent, m_shownLod);
        }

        if (m_meshVisible)
        {
            {
                const RenderCpuStatistics::PartScope part("sa2.removeDeletedWearables");
                self->removeDeletedWearables();
            }

            bool refreshed;
            {
                const RenderCpuStatistics::PartScope part("sa2.refreshShownLodChoice");
                refreshed = self->refreshShownLodChoice();
            }
            if (!refreshed)
            {
                if (m_fade == FS_uninitialized)
                    m_fade = FS_waitingForLoadCompletion;
            }
            else
            {
                if (m_fade == FS_uninitialized)
                {
                    m_fade = FS_fadingIn;
                    m_fadeAmount = 0.0f;
                }
                m_environment->setMostRecentVisibleGraphicsFrameNumber(Graphics::getFrameNumber());

                // batch rendering: only without fading; once batched the near fraction gives hysteresis (the test switch, when set, replaces disableBatcher)
                const bool batcherEnabled = s_batchRendererTestOverride >= 0 ? s_batchRendererTestOverride != 0 : !s_disableBatcher;
                bool useBatch = false;
                if (batcherEnabled && m_fade == FS_notFading)
                {
                    if (m_lastRenderBatched || s_uiContextEnabled)
                    {
                        useBatch = !(s_batchRendererStartNearFraction <= screenFraction);
                        if (!s_uiContextEnabled)
                            m_lastRenderBatched = useBatch;
                    }
                    else
                    {
                        useBatch = (screenFraction < s_batchRendererStartFarFraction) || (screenFraction == s_batchRendererStartFarFraction);
                        m_lastRenderBatched = useBatch;
                    }
                }
                else if (!s_uiContextEnabled)
                {
                    m_lastRenderBatched = false;
                }

                // skinning mode: none below the no skinning fraction, hard skinning below the hard fraction unless the template forces soft skinning
                const bool mustUseSoftSkinning = getSkeletalAppearanceTemplate().mustUseSoftSkinning();
                ShaderPrimitive::SkinningMode skinningMode;
                if (ConfigClientSkeletalAnimation::getNoSkinningScreenFraction() < screenFraction)
                {
                    if (mustUseSoftSkinning || (!m_hardSkinningForced && ConfigClientSkeletalAnimation::getHardSkinningScreenFraction() < screenFraction))
                        skinningMode = ShaderPrimitive::SM_softSkinning;
                    else
                        skinningMode = ShaderPrimitive::SM_hardSkinning;
                }
                else
                {
                    skinningMode = ShaderPrimitive::SM_noSkinning;
                }

                const ShaderPrimitiveVector &primitives = getDisplayLodShaderPrimitives();
                RenderCpuStatistics::PartScope primitivesPart("sa2.primitives");
                for (size_t i = 0; i < primitives.size(); ++i)
                {
                    ShaderPrimitive *const primitive = primitives[i];
                    primitive->setSkinningMode(skinningMode);
                    setPrimitiveEveryOtherFrameSkinningEnabled(*primitive, m_alternateFrameSkinning);
                    if (!useBatch)
                    {
                        if (m_fade == FS_notFading)
                            ShaderPrimitiveSorter::add(*primitive);
                        else
                            ShaderPrimitiveSorter::addWithAlphaFadeOpacity(*primitive, true, m_fadeAmount, true, m_fadeAmount);
                    }
                }
                primitivesPart.finish();
                if (useBatch)
                {
                    const RenderCpuStatistics::PartScope part("sa2.addToBatchRenderer");
                    addToBatchRenderer(*this);
                }

                // the attached objects follow their transforms of the skeleton
                if (m_attachments && !m_attachments->empty() && m_attachmentsVisible)
                {
                    const RenderCpuStatistics::PartScope part("sa2.attachments");
                    const Skeleton *const skeleton = self->getDisplayLodSkeleton();
                    const Transform *const jointToRoot = skeleton->getJointToRootTransformArray();
                    bool destroyedAttachment = false;
                    size_t i = 0;
                    while (i < m_attachments->size())
                    {
                        AttachedAppearance *const attached = (*m_attachments)[i];
                        if (attached->isHidden())
                        {
                            ++i;
                            continue;
                        }
                        Object *const attachedObject = attached->getObject();
                        Appearance *const attachedAppearance = attachedObject ? attachedObject->getAppearance() : nullptr;
                        if (!attachedAppearance)
                        {
                            delete attached;
                            m_attachments->erase(m_attachments->begin() + static_cast<std::ptrdiff_t>(i));
                            destroyedAttachment = true;
                            continue;
                        }
                        Transform attachedToWorld(Transform::IF_none);
                        attachedToWorld.multiply(owner->getTransform_o2w(), jointToRoot[attached->getTransformIndex(m_shownLod)]);
                        attachedAppearance->setTransform_w(attachedToWorld);
                        {
                            const RenderCpuStatistics::PartScope setPart("sa2.attachments.setTransform_o2p");
                            attachedObject->setTransform_o2p(attachedToWorld);   // copies the transform and calls positionAndRotationChanged(false, oldPosition)
                        }
                        {
                            const RenderCpuStatistics::PartScope renderPart("sa2.attachments.render", RenderCpuStatistics::classOf(*attachedAppearance));
                            attachedAppearance->objectListCameraRender();
                        }
                        ++i;
                    }
                    if (destroyedAttachment && s_destroyedAttachmentWearableCallback)
                        s_destroyedAttachmentWearableCallback(*owner);
                }
            }

            if (s_uiContextEnabled)
                m_shownLod = previousDisplayLod;
        }
        else if (s_uiContextEnabled)
        {
            m_shownLod = previousDisplayLod;
        }
    }

    // (the optional mesh extent debug drawing of the original is not reconstructed)
    m_targetPointKnown = false;
}
