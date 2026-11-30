// CuiWidget3dObjectListViewerProperties.cpp -- the property names, SetProperty / GetProperty / GetPropertyNames / GetLinkPropertyNames of CuiWidget3dObjectListViewer.
// See CuiWidget3dObjectListViewer.h.  Addresses: SetProperty, GetProperty, GetLinkPropertyNames, GetPropertyNames; the static
// UILowerStrings are initialised by (one 0x30 byte stub each).
#include "CuiWidget3dObjectListViewer.h"

#include "CuiWidget3dCommon.h"
#include "CuiWidget3dLabel.h"
#include "Light.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "UIRectangleStyle.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>

typedef CuiWidget3dObjectListViewer Viewer;
using CuiWidget3d::F;

const UILowerString Viewer::PropertyName::AutoZoomOutOnly("AutoZoomOutOnly");
const UILowerString Viewer::PropertyName::CameraAutoZoom("CameraAutoZoom");
const UILowerString Viewer::PropertyName::CameraCompensateScale("CameraCompensateScale");
const UILowerString Viewer::PropertyName::CameraFitBone("CameraFitBone");
const UILowerString Viewer::PropertyName::CameraForceTarget("CameraForceTarget");
const UILowerString Viewer::PropertyName::CameraLodBias("CameraLodBias");
const UILowerString Viewer::PropertyName::CameraLodBiasOverride("CameraLodBiasOverride");
const UILowerString Viewer::PropertyName::CameraLookAt("CameraLookAt");
const UILowerString Viewer::PropertyName::CameraLookAtBone("CameraLookAtBone");
const UILowerString Viewer::PropertyName::CameraLookAtCenter("CameraLookAtCenter");
const UILowerString Viewer::PropertyName::CameraPitch("CameraPitch");
const UILowerString Viewer::PropertyName::CameraRoll("CameraRoll");
const UILowerString Viewer::PropertyName::CameraTransformToObj("CameraTransformToObj");
const UILowerString Viewer::PropertyName::CameraYaw("CameraYaw");
const UILowerString Viewer::PropertyName::DragPitchMax("DragPitchMax");
const UILowerString Viewer::PropertyName::DragPitchMin("DragPitchMin");
const UILowerString Viewer::PropertyName::DragPitchOk("DragPitchOk");
const UILowerString Viewer::PropertyName::DragYawOk("DragYawOk");
const UILowerString Viewer::PropertyName::DrawName("DrawName");
const UILowerString Viewer::PropertyName::FieldOfView("FieldOfView");
const UILowerString Viewer::PropertyName::FitDistanceFactor("FitDistanceFactor");
const UILowerString Viewer::PropertyName::FitRect("FitRect");
const UILowerString Viewer::PropertyName::LightAmbientColor("LightAmbientColor");
const UILowerString Viewer::PropertyName::LightColor("LightColor");
const UILowerString Viewer::PropertyName::LightColor2("LightColor2");
const UILowerString Viewer::PropertyName::LightLockToCamera("LightLockToCamera");
const UILowerString Viewer::PropertyName::LightPitch("LightPitch");
const UILowerString Viewer::PropertyName::LightPitch2("LightPitch2");
const UILowerString Viewer::PropertyName::LightYaw("LightYaw");
const UILowerString Viewer::PropertyName::LightYaw2("LightYaw2");
const UILowerString Viewer::PropertyName::LookAtBoneOnlyY("LookAtBoneOnlyY");
const UILowerString Viewer::PropertyName::ObjectDataSource("ObjectDataSource");
const UILowerString Viewer::PropertyName::OverrideShader("OverrideShader");
const UILowerString Viewer::PropertyName::OverrideShaderTexture("OverrideShaderTexture");
const UILowerString Viewer::PropertyName::Paused("Paused");
const UILowerString Viewer::PropertyName::RenderObjectEffects("RenderObjectEffects");
const UILowerString Viewer::PropertyName::RStyleOverlay("RStyleOverlay");
const UILowerString Viewer::PropertyName::RStyleOverlayColor("RStyleOverlayColor");
const UILowerString Viewer::PropertyName::RStyleOverlayOpacity("RStyleOverlayOpacity");
const UILowerString Viewer::PropertyName::RotateSpeed("RotateSpeed");
const UILowerString Viewer::PropertyName::ScaleMaxOverride("ScaleMaxOverride");
const UILowerString Viewer::PropertyName::Shadows("Shadows");
const UILowerString Viewer::PropertyName::TextStyleBottom("TextStyleBottom");
const UILowerString Viewer::PropertyName::TextStyleTop("TextStyleTop");
const UILowerString Viewer::PropertyName::SetObject("SetObject");                              // a method name, not a property
const UILowerString Viewer::PropertyName::ClearObjects("ClearObjects");

namespace
{
    // CuiUtils::FormatVector: "%g,%g,%g"
    UIString formatVector(const Vector &v)
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%g,%g,%g", static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z));
        return UIUnicode::narrowToWide(buffer);
    }

    // CuiUtils::FormatColor of a float colour: the channels * 255 truncated (__ftol), formatted as "#RRGGBB"
    bool formatColorArgb(UIString &out, const VectorArgb &c)
    {
        const UIColor color(static_cast<unsigned char>(UIFtol(static_cast<double>(c.r) * 255.0)), static_cast<unsigned char>(UIFtol(static_cast<double>(c.g) * 255.0)),
                            static_cast<unsigned char>(UIFtol(static_cast<double>(c.b) * 255.0)), static_cast<unsigned char>(UIFtol(static_cast<double>(c.a) * 255.0)));
        return UIUtils::FormatColor(out, color);
    }
}

void Viewer::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::ObjectDataSource);
    in.push_back(PropertyName::TextStyleBottom);
    in.push_back(PropertyName::TextStyleTop);
    in.push_back(PropertyName::RStyleOverlay);
    UIWidget::GetLinkPropertyNames(in);
}

void Viewer::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    static const UILowerString *const names[] = {
        &PropertyName::AutoZoomOutOnly, &PropertyName::CameraAutoZoom, &PropertyName::CameraCompensateScale, &PropertyName::CameraFitBone,
        &PropertyName::CameraForceTarget, &PropertyName::CameraLodBias, &PropertyName::CameraLodBiasOverride, &PropertyName::CameraLookAt,
        &PropertyName::CameraLookAtBone, &PropertyName::CameraLookAtCenter, &PropertyName::CameraPitch, &PropertyName::CameraRoll,
        &PropertyName::CameraTransformToObj, &PropertyName::CameraYaw, &PropertyName::DragPitchMax, &PropertyName::DragPitchMin, &PropertyName::DragPitchOk,
        &PropertyName::DragYawOk, &PropertyName::FieldOfView, &PropertyName::FitDistanceFactor, &PropertyName::FitRect, &PropertyName::LightAmbientColor,
        &PropertyName::LightColor, &PropertyName::LightColor2, &PropertyName::LightLockToCamera, &PropertyName::LightPitch, &PropertyName::LightPitch2,
        &PropertyName::LightYaw, &PropertyName::LightYaw2, &PropertyName::LookAtBoneOnlyY, &PropertyName::ObjectDataSource, &PropertyName::OverrideShader,
        &PropertyName::OverrideShaderTexture, &PropertyName::Paused, &PropertyName::RenderObjectEffects, &PropertyName::RStyleOverlay,
        &PropertyName::RStyleOverlayColor, &PropertyName::RStyleOverlayOpacity, &PropertyName::RotateSpeed, &PropertyName::ScaleMaxOverride, &PropertyName::Shadows,
        &PropertyName::TextStyleBottom, &PropertyName::TextStyleTop };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        in.push_back(*names[i]);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool Viewer::SetProperty(const UILowerString &name, const UIString &value)
{
    const X87::Rounder q;
    bool b = false;
    float f = 0.0f;

    if (name == PropertyName::SetObject)                                                 // the argument is a NetworkId string
    {
        Object *const object = NetworkIdManager::getObjectById(NetworkId(UIUnicode::wideToNarrow(value)));
        setSingleObject(object);
        if (!(m_flags & F_ForceTarget))
        {
            setViewDirty(true);
            setFlag(F_ForceTarget, true);
            updateCamera();
            setFlag(F_ForceTarget, false);
        }
        return true;
    }
    if (name == PropertyName::ClearObjects)
    {
        clearObjects();
        return true;
    }
    if (name == PropertyName::CameraTransformToObj)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_TransformToObject, b);
        return true;
    }
    if (name == PropertyName::CameraLookAt)
    {
        float v[3] = { 0.0f, 0.0f, 0.0f };
        if (!CuiWidget3d::parseVector(value, v))
            return false;
        setCameraLookAt(Vector(v[0], v[1], v[2]), false);
        return true;
    }
    if (name == PropertyName::CameraLookAtBone)
    {
        setCameraLookAtBone(UIUnicode::wideToNarrow(value));
        return true;
    }
    if (name == PropertyName::CameraFitBone)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setCameraFitBone(b);
        return true;
    }
    if (name == PropertyName::DragYawOk)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_DragYawOk, b);
        return true;
    }
    if (name == PropertyName::DragPitchOk)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_DragPitchOk, b);
        return true;
    }
    if (name == PropertyName::LookAtBoneOnlyY)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_LookAtBoneOnlyY, b);
        return true;
    }
    if (name == PropertyName::CameraYaw)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        setCameraYaw(f, false);
        return true;
    }
    if (name == PropertyName::CameraPitch)
        return UIUtils::ParseFloat(value, m_pitch);                                      // stored as it is: neither wrapped nor the target changed
    if (name == PropertyName::CameraRoll)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        setCameraRoll(f);
        return true;
    }
    if (name == PropertyName::CameraLodBias)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        setCameraLodBias(f);
        return true;
    }
    if (name == PropertyName::CameraLodBiasOverride)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setCameraLodBiasOverride(b);
        return true;
    }
    if (name == PropertyName::CameraForceTarget)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_ForceTarget, b);
        return true;
    }
    if (name == PropertyName::CameraAutoZoom)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setCameraAutoZoom(b);
        return true;
    }
    if (name == PropertyName::CameraCompensateScale)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_CompensateScale, b);
        return true;
    }
    if (name == PropertyName::AutoZoomOutOnly)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_AutoZoomOutOnly, b);
        return true;
    }
    if (name == PropertyName::CameraLookAtCenter)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setCameraLookAtCenter(b);
        return true;
    }
    if (name == PropertyName::LightYaw)
        return UIUtils::ParseFloat(value, m_lightYaw);
    if (name == PropertyName::LightYaw2)
        return UIUtils::ParseFloat(value, m_lightYaw2);
    if (name == PropertyName::LightPitch)
        return UIUtils::ParseFloat(value, m_lightPitch);
    if (name == PropertyName::LightPitch2)
        return UIUtils::ParseFloat(value, m_lightPitch2);
    if (name == PropertyName::FieldOfView)
    {
        if (!UIUtils::ParseFloat(value, m_fieldOfView))
            return false;
        m_fieldOfView = F(q(q(static_cast<double>(m_fieldOfView) * static_cast<double>(CuiWidget3d::kPi)) * static_cast<double>(0.0055555557f)));   // degrees -> radians
        return true;
    }
    if (name == PropertyName::LightAmbientColor)
    {
        if (!CuiWidget3d::parseColorArgb(value, m_lightAmbientColor))
            return false;
        m_ambientLight->setDiffuseColor(m_lightAmbientColor);
        return true;
    }
    if (name == PropertyName::LightColor)
    {
        if (!CuiWidget3d::parseColorArgb(value, m_lightColor))
            return false;
        refreshLightProperty(m_keyLight, m_lightColor);
        return true;
    }
    if (name == PropertyName::LightColor2)
    {
        if (!CuiWidget3d::parseColorArgb(value, m_lightColor2))
            return false;
        refreshLightProperty(m_fillLight, m_lightColor2);
        return true;
    }
    if (name == PropertyName::LightLockToCamera)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_LightLockToCamera, b);
        return true;
    }
    if (name == PropertyName::FitRect)
    {
        UIRect rect(0, 0, 0, 0);
        if (!UIUtils::ParseRect(value, rect))
            return false;
        setFitRect(rect);
        return true;
    }
    if (name == PropertyName::DragPitchMax)
        return UIUtils::ParseFloat(value, m_dragPitchMax);
    if (name == PropertyName::DragPitchMin)
        return UIUtils::ParseFloat(value, m_dragPitchMin);
    if (name == PropertyName::ScaleMaxOverride)
        return UIUtils::ParseFloat(value, m_scaleMaxOverride);
    if (name == PropertyName::RenderObjectEffects)
        return UIUtils::ParseBoolean(value, m_renderObjectEffects);
    if (name == PropertyName::Shadows)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_Shadows, b);
        return true;
    }
    if (name == PropertyName::FitDistanceFactor)
    {
        f = 1.0f;
        if (!UIUtils::ParseFloat(value, f))
            return false;
        setFitDistanceFactor(f);
        return true;
    }
    if (name == PropertyName::RotateSpeed)
    {
        f = 1.0f;
        if (!UIUtils::ParseFloat(value, f))
            return false;
        setRotateSpeed(f);
        return true;
    }
    if (name == PropertyName::ObjectDataSource)
    {
        UIBaseObject *const dataSource = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIDataSource);
        if (dataSource || value.empty())
        {
            setObjectDataSource(dataSource);
            RemoveProperty(name);
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::OverrideShader)
    {
        if (UIUtils::ParseBoolean(value, b))
            setOverrideTexture(UIUnicode::wideToNarrow(value), b);                       // the original passes the value text as the shader template name
        return true;                                                                     // true even when the text is not a boolean (as the original)
    }
    if (name == PropertyName::OverrideShaderTexture)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setFlag(F_OverrideShaderTexture, b);
        return true;
    }
    if (name == PropertyName::Paused)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setPaused(b);
        return true;
    }
    if (name == PropertyName::RStyleOverlay)
    {
        UIBaseObject *const style = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIRectangleStyle);
        if (style || value.empty())
        {
            setRStyleOverlay(static_cast<UIRectangleStyle *>(style));
            RemoveProperty(name);
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::RStyleOverlayColor)
        return UIUtils::ParseColor(value, m_rStyleOverlayColor);
    if (name == PropertyName::RStyleOverlayOpacity)
        return UIUtils::ParseFloat(value, m_rStyleOverlayOpacity);
    if (name == PropertyName::TextStyleBottom)
    {
        UITextStyle *const style = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (style || value.empty())
        {
            setTextStyle(2, style);
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::TextStyleTop)
    {
        UITextStyle *const style = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (style || value.empty())
        {
            setTextStyle(0, style);
            setTextStyle(1, style);
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    return UIWidget::SetProperty(name, value);
}

bool Viewer::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::CameraTransformToObj)
        return UIUtils::FormatBoolean(value, (m_flags & F_TransformToObject) != 0);
    if (name == PropertyName::CameraLookAt)
    {
        value = formatVector(m_lookAt);                                                  // +0x10c
        return true;
    }
    if (name == PropertyName::CameraLookAtBone)
    {
        value = UIUnicode::narrowToWide(m_boneName);
        return true;
    }
    if (name == PropertyName::CameraFitBone)
        return UIUtils::FormatBoolean(value, (m_flags & F_FitBone) != 0);
    if (name == PropertyName::LookAtBoneOnlyY)
        return UIUtils::FormatBoolean(value, (m_flags & F_LookAtBoneOnlyY) != 0);
    if (name == PropertyName::CameraYaw)
        return UIUtils::FormatFloat(value, m_yaw);
    if (name == PropertyName::CameraForceTarget)
        return UIUtils::FormatBoolean(value, (m_flags & F_ForceTarget) != 0);
    if (name == PropertyName::CameraLodBias)
        return UIUtils::FormatFloat(value, m_cameraLodBias);
    if (name == PropertyName::CameraLodBiasOverride)
        return UIUtils::FormatFloat(value, (m_flags & F_LodBiasOverride) ? 1.0f : 0.0f);   // the flag bit through fild into FormatFloat
    if (name == PropertyName::CameraPitch)
        return UIUtils::FormatFloat(value, m_pitch);
    if (name == PropertyName::CameraRoll)
        return UIUtils::FormatFloat(value, m_roll);
    if (name == PropertyName::LightYaw)
        return UIUtils::FormatFloat(value, m_lightYaw);
    if (name == PropertyName::LightYaw2)
        return UIUtils::FormatFloat(value, m_lightYaw2);
    if (name == PropertyName::LightPitch)
        return UIUtils::FormatFloat(value, m_lightPitch);
    if (name == PropertyName::LightPitch2)
        return UIUtils::FormatFloat(value, m_lightPitch2);
    if (name == PropertyName::LightAmbientColor)
        return formatColorArgb(value, m_lightAmbientColor);
    if (name == PropertyName::LightColor)
        return formatColorArgb(value, m_lightColor);
    if (name == PropertyName::LightColor2)
        return formatColorArgb(value, m_lightColor2);
    if (name == PropertyName::LightLockToCamera)
        return UIUtils::FormatBoolean(value, (m_flags & F_LightLockToCamera) != 0);
    if (name == PropertyName::FieldOfView)
    {
        const X87::Rounder q;
        return UIUtils::FormatFloat(value, F(q(q(static_cast<double>(180.0f) / static_cast<double>(CuiWidget3d::kPi)) * m_fieldOfView)));
    }
    if (name == PropertyName::FitRect)
        return UIUtils::FormatRect(value, m_fitRect);
    if (name == PropertyName::AutoZoomOutOnly)
        return UIUtils::FormatBoolean(value, (m_flags & F_AutoZoomOutOnly) != 0);
    if (name == PropertyName::DragPitchMax)
        return UIUtils::FormatFloat(value, m_dragPitchMax);
    if (name == PropertyName::DragPitchMin)
        return UIUtils::FormatFloat(value, m_dragPitchMin);
    if (name == PropertyName::DragYawOk)
        return UIUtils::FormatBoolean(value, (m_flags & F_DragYawOk) != 0);
    if (name == PropertyName::DragPitchOk)
        return UIUtils::FormatBoolean(value, (m_flags & F_DragPitchOk) != 0);
    if (name == PropertyName::CameraCompensateScale)
        return UIUtils::FormatBoolean(value, (m_flags & F_CompensateScale) != 0);
    if (name == PropertyName::ScaleMaxOverride)
        return UIUtils::FormatFloat(value, m_scaleMaxOverride);
    if (name == PropertyName::CameraLookAtCenter)
        return UIUtils::FormatBoolean(value, (m_flags & F_LookAtCenter) != 0);
    if (name == PropertyName::Shadows)
        return UIUtils::FormatBoolean(value, (m_flags & F_Shadows) != 0);
    if (name == PropertyName::FitDistanceFactor)
        return UIUtils::FormatFloat(value, m_fitDistanceFactor);
    if (name == PropertyName::RotateSpeed)
        return UIUtils::FormatFloat(value, m_rotateSpeed);
    if (name == PropertyName::ObjectDataSource)
    {
        if (m_objectDataSource && m_objectDataSource->getDataSource())
        {
            UINarrowString path;
            GetPathTo(path, m_objectDataSource->getDataSource());
            value = UIUnicode::narrowToWide(path);
            return true;
        }
    }
    else if (name == PropertyName::OverrideShader)
        return UIUtils::FormatBoolean(value, (m_flags & F_OverrideShader) != 0);
    else if (name == PropertyName::OverrideShaderTexture)
        return UIUtils::FormatBoolean(value, (m_flags & F_OverrideShaderTexture) != 0);
    else if (name == PropertyName::Paused)
        return UIUtils::FormatBoolean(value, (m_flags & F_Paused) != 0);
    else if (name == PropertyName::CameraAutoZoom)
        return UIUtils::FormatBoolean(value, (m_flags & F_AutoZoom) != 0);
    else if (name == PropertyName::TextStyleBottom)
    {
        if (m_labels[2] && m_labels[2]->getStyle())
        {
            value = m_labels[2]->getStyle()->GetFontName();             // the wstring at UITextStyle+0x430
            return true;
        }
    }
    else if (name == PropertyName::TextStyleTop)
    {
        if (m_labels[1] && m_labels[1]->getStyle())
        {
            value = m_labels[1]->getStyle()->GetFontName();
            return true;
        }
    }
    else if (name == PropertyName::RenderObjectEffects)
        return UIUtils::FormatBoolean(value, m_renderObjectEffects);
    else if (name == PropertyName::RStyleOverlay)
    {
        if (m_rStyleOverlay)
        {
            UINarrowString path;
            GetPathTo(path, m_rStyleOverlay);
            value = UIUnicode::narrowToWide(path);
            return true;
        }
    }
    else if (name == PropertyName::RStyleOverlayColor)
        return UIUtils::FormatColor(value, m_rStyleOverlayColor);
    else if (name == PropertyName::RStyleOverlayOpacity)
        return UIUtils::FormatFloat(value, m_rStyleOverlayOpacity);
    return UIWidget::GetProperty(name, value);
}
