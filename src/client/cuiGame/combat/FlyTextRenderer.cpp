// FlyTextRenderer.cpp -- see FlyTextRenderer.h.
#include "FlyTextRenderer.h"

#include "CuiObjectTextManager.h"
#include "CuiOverlayHost.h"
#include "FadingTextAppearance.h"
#include "Object.h"
#include "Transform.h"
#include "UITypes.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cstdio>
#include <cstring>

namespace
{
    FlyTextRenderer::Services s_services;
    bool s_hiddenUnimplementedLogged = false;
    int s_skipped = 0;
}

FlyTextRenderer::Services &FlyTextRenderer::services() { return s_services; }

void FlyTextRenderer::reset()
{
    s_services = Services();
    s_hiddenUnimplementedLogged = false;
    s_skipped = 0;
}

int FlyTextRenderer::getSkippedCount() { return s_skipped; }

void FlyTextRenderer::install() { FadingTextAppearance::setRenderHook(&FlyTextRenderer::render); }

void FlyTextRenderer::render(const FadingTextAppearance &text)
{
    const Object *const owner = text.getOwner();
    if (!owner || !owner->isChildObject())
    {
        ++s_skipped;
        return;
    }
    const Object *const attachedTo = owner->getAttachedTo();
    if (!attachedTo)
    {
        ++s_skipped;
        return;
    }
    CuiOverlay::CuiOverlayHost &host = CuiOverlay::CuiOverlayHost::get();
    const CuiOverlay::ObjectHandle camera = host.getCamera();
    if (!camera)
    {
        ++s_skipped;
        return;
    }

    CuiOverlay::TextEnqueueInfo info;
    info.screenVect = Vector(0.0f, 0.0f, 0.0f);
    info.worldDistance = 0.0f;
    info.opacity = 1.0f;
    info.backgroundOpacity = 1.0f;
    info.textColor = UIColor(0, 0, 0, 255);
    info.textWeight = text.getFlag() ? CuiOverlay::TextEnqueueInfo::TW_heavy : CuiOverlay::TextEnqueueInfo::TW_normal;
    uint32_t scaleBits = text.getScaleBits();
    std::memcpy(&info.textSize, &scaleBits, sizeof(scaleBits));                 // the size word is copied bit for bit
    info.imageStyle = nullptr;
    info.imageStyle2 = nullptr;
    info.id = attachedTo->getNetworkId().getValue();
    info.updateOffset = true;

    const Vector ownerPosition = owner->getTransform_o2w().getPosition_p();     // the column 3

    if (!text.getDistanceScaled())
    {
        bool hidden = false;
        if (s_services.isHidden)
            hidden = s_services.isHidden(attachedTo->getNetworkId());
        else if (!s_hiddenUnimplementedLogged)
        {
            s_hiddenUnimplementedLogged = true;
            std::fprintf(stderr, "UNIMPLEMENTED: FlyTextRenderer: the CuiManager hide list is not bound; no fly text is hidden\n");
        }
        if (hidden)
            return;
    }

    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    const Vector inCamera = cameraInfo.o2w.rotateTranslate_p2l(ownerPosition);
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (!host.projectInCameraSpace(camera, inCamera, &x, &y, &z, false))
        return;

    info.screenVect = Vector(x, y, z);
    X87::Rounder q;
    if (text.getFading())
    {
        const Vector cameraPosition = cameraInfo.o2w.getPosition_p();
        // dx is stored as a float, dy / dz stay in registers; sqrt((dz*dz + dy*dy) + dx*dx)
        const float dx = (q.e(cameraPosition.x) - ownerPosition.x).toFloat();
        const X87::Ext dy = q.e(cameraPosition.y) - ownerPosition.y;
        const X87::Ext dz = q.e(cameraPosition.z) - ownerPosition.z;
        info.worldDistance = q.sqrt(dz * dz + dy * dy + q.e(dx) * dx).toFloat();
    }
    else
        info.worldDistance = 1.0f;

    // the height of the creature's name tags
    int lastFrameOffset = 0;
    CuiObjectTextManager::getObjectHeadPointOffset(info.id, &lastFrameOffset);  // the return value is dropped
    long headX = 0, headY = 0;
    if (CuiObjectTextManager::getObjectHeadPoint(attachedTo, camera, 0.0f, headX, headY))
    {
        const float tagY = static_cast<float>(static_cast<int>(headY) + lastFrameOffset);
        if (!(info.screenVect.y < tagY))
            info.screenVect.y = tagY;                                           // the smaller one stays (the tag height on equal or unordered)
    }

    info.opacity = text.getAlpha();
    info.backgroundOpacity = 0.0f;
    const uint32_t rgba = text.getColor();                                      // the four bytes r, g, b, a
    info.textColor = UIColor(static_cast<uint8_t>(rgba & 0xff), static_cast<uint8_t>((rgba >> 8) & 0xff), static_cast<uint8_t>((rgba >> 16) & 0xff),
                             static_cast<uint8_t>((rgba >> 24) & 0xff));
    info.updateOffset = false;
    host.enqueueText(text.getText(), info);
}
