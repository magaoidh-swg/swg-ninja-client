// Production hooks used by the original character-creation preview screens.
#include "CreationPreviewBindings.h"
#include "CuiWidgets3dBoundWidgets.h"
#include "CuiTurntableAdapter.h"
#include "CuiIconManager.h"
#include "CuiIconViewer.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "ClientObject.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "Appearance.h"
#include "BoxExtent.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "UIVolumePage.h"
#include <limits>

namespace
{
    bool s_installed = false;
    SwgCuiCreationHost::Services s_creation;
    SwgCuiCustomizationHost::Services s_customization;
    CuiWidget3dObjectListViewer *viewer(void *w) { return w ? dynamic_cast<CuiWidget3dObjectListViewer *>(static_cast<UIWidget *>(w)) : nullptr; }
    CuiTurntableAdapter *turntable(void *t) { return static_cast<CuiTurntableAdapter *>(t); }
}

void CreationPreviewBindings::install()
{
    if (s_installed)
        return;
    auto &creation = SwgCuiCreationHost::services();
    auto &customization = SwgCuiCustomizationHost::services();
    s_creation = creation;
    s_customization = customization;
    creation.turntableCreate = [](void *w) -> void *
    {
        auto *v = viewer(w);
        return v ? new CuiTurntableAdapter(*v) : nullptr;
    };
    creation.turntableDestroy = [](void *t) { delete turntable(t); };
    creation.turntableArrange = [](void *t)
    {
        if (t)
            turntable(t)->arrange();
    };
    creation.turntableTurnTo = [](void *t, int i, bool sound)
    {
        if (t)
            turntable(t)->turnTo(i, sound);
    };
    creation.turntableUpdate = [](void *t, float)
    {
        if (t)
            turntable(t)->Notify(nullptr, nullptr, UINotification::ObjectChanged);
    };
    creation.turntableGetCurrentObject = [](void *t) -> void * { return t ? turntable(t)->getCurrentObject() : nullptr; };
    creation.turntableSetSpacingModifier = [](void *t, float f)
    {
        if (t)
            turntable(t)->setSpacingModifier(f);
    };
    creation.turntableSetTurnToFace = [](void *t, bool b)
    {
        if (t)
            turntable(t)->setTurnToFace(b);
    };
    // The rest (scale, alter/conclude, detail preload) is already in
    // SwgCuiAvatarCreationHelper::duplicateCreature and must not run twice.
    creation.createCreatureLike = [](const void *p) -> void *
    {
        const Object *const base = static_cast<const Object *>(p);
        const ObjectTemplate *const objectTemplate = base ? base->getObjectTemplate() : nullptr;
        Object *const object = objectTemplate ? objectTemplate->createObject() : nullptr;
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(object);
        if (!creature)
        {
            delete object;
            return nullptr;
        }
        creature->setController(new CreatureController(creature));
        creature->endBaselines();
        return creature;
    };
    creation.createPedestal = [](const std::string &name) -> void *
    {
        Object *const object = ObjectTemplateList::createObject(name);
        if (ClientObject *const client = dynamic_cast<ClientObject *>(object))
            client->endBaselines();
        return object;
    };
    customization.createViewer = []() -> UIWidget * { return new CuiWidget3dObjectListViewerBound; };
    customization.createObjectIcon = [](void *p) -> UIWidget *
    {
        Object *const object = static_cast<Object *>(p);
        CuiIconViewer *const icon = object ? CuiIconManager::createObjectIcon(*object, nullptr) : nullptr;
        return icon ? &icon->widget() : nullptr;
    };
    // center only direct children; scrolling is clamped by UIWidget.
    customization.volumePageCenterChild = [](UIWidget *page, UIWidget *child)
    {
        if (page && child && child->GetParent() == page)
            page->SetScrollLocation(UIPoint(child->GetLocation().x + (child->GetSize().x - page->GetSize().x) / 2,
                                            child->GetLocation().y + (child->GetSize().y - page->GetSize().y) / 2));
    };
    customization.viewerGetCameraLookAtBone = [](const void *w) -> std::string
    {
        auto *v = w ? dynamic_cast<const CuiWidget3dObjectListViewer *>(static_cast<const UIWidget *>(w)) : nullptr;
        UIString bone;
        if (v)
            v->GetProperty(CuiWidget3dObjectListViewer::PropertyName::CameraLookAtBone, bone);
        return UIUnicode::wideToNarrow(bone);
    };
    customization.setMoodUi = [](void *p)
    {
        if (auto *creature = p ? dynamic_cast<CreatureObject *>(static_cast<Object *>(p)) : nullptr)
        {
            creature->setMood(0);
            creature->setAnimationMood("ui");
        }
    };
    customization.getPedestalBoxTop = [](const void *p) -> float
    {
        const Object *const object = static_cast<const Object *>(p);
        const Appearance *const appearance = object ? object->getAppearance() : nullptr;
        const BoxExtent *const box = appearance ? dynamic_cast<const BoxExtent *>(appearance->getExtent()) : nullptr;
        return box ? box->getTop() : std::numeric_limits<float>::quiet_NaN();
    };
    customization.moveInObjectSpace = [](void *p, float x, float y, float z)
    {
        if (p)
            static_cast<Object *>(p)->move_o(Vector(x, y, z));
    };
    customization.getAppearanceTemplateName = [](const void *p) -> std::string
    {
        const Object *const object = static_cast<const Object *>(p);
        const Appearance *const appearance = object ? object->getAppearance() : nullptr;
        const char *const name = appearance ? appearance->getAppearanceTemplateName() : nullptr;
        return name ? name : "";
    };
    s_installed = true;
}

void CreationPreviewBindings::remove()
{
    if (!s_installed)
        return;
    auto &creation = SwgCuiCreationHost::services();
    auto &customization = SwgCuiCustomizationHost::services();
    creation.turntableCreate = s_creation.turntableCreate;
    creation.turntableDestroy = s_creation.turntableDestroy;
    creation.turntableArrange = s_creation.turntableArrange;
    creation.turntableTurnTo = s_creation.turntableTurnTo;
    creation.turntableUpdate = s_creation.turntableUpdate;
    creation.turntableGetCurrentObject = s_creation.turntableGetCurrentObject;
    creation.turntableSetSpacingModifier = s_creation.turntableSetSpacingModifier;
    creation.turntableSetTurnToFace = s_creation.turntableSetTurnToFace;
    creation.createCreatureLike = s_creation.createCreatureLike;
    creation.createPedestal = s_creation.createPedestal;
    customization.createViewer = s_customization.createViewer;
    customization.createObjectIcon = s_customization.createObjectIcon;
    customization.volumePageCenterChild = s_customization.volumePageCenterChild;
    customization.viewerGetCameraLookAtBone = s_customization.viewerGetCameraLookAtBone;
    customization.setMoodUi = s_customization.setMoodUi;
    customization.getPedestalBoxTop = s_customization.getPedestalBoxTop;
    customization.moveInObjectSpace = s_customization.moveInObjectSpace;
    customization.getAppearanceTemplateName = s_customization.getAppearanceTemplateName;
    s_creation = SwgCuiCreationHost::Services();
    s_customization = SwgCuiCustomizationHost::Services();
    s_installed = false;
}
