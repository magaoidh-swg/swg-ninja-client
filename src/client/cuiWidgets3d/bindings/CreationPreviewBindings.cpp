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
    bool s_installed=false;
    SwgCuiCreationHost::Services s_creation;
    SwgCuiCustomizationHost::Services s_customization;
    CuiWidget3dObjectListViewer *viewer(void *w) { return w ? dynamic_cast<CuiWidget3dObjectListViewer *>(static_cast<UIWidget *>(w)) : nullptr; }
    CuiTurntableAdapter *turntable(void *t) { return static_cast<CuiTurntableAdapter *>(t); }
}
void CreationPreviewBindings::install()
{
    if(s_installed) return;
    auto &c=SwgCuiCreationHost::services();
    auto &u=SwgCuiCustomizationHost::services();
    s_creation=c; s_customization=u;
    c.turntableCreate=[](void *w)->void * { auto *v=viewer(w); return v ? new CuiTurntableAdapter(*v) : nullptr; };
    c.turntableDestroy=[](void *t) { delete turntable(t); };
    c.turntableArrange=[](void *t) { if(t) turntable(t)->arrange(); };
    c.turntableTurnTo=[](void *t,int i,bool sound) { if(t) turntable(t)->turnTo(i,sound); };
    c.turntableUpdate=[](void *t,float) { if(t) turntable(t)->Notify(nullptr,nullptr,UINotification::ObjectChanged); };
    c.turntableGetCurrentObject=[](void *t)->void * { return t ? turntable(t)->getCurrentObject() : nullptr; };
    c.turntableSetSpacingModifier=[](void *t,float f) { if(t) turntable(t)->setSpacingModifier(f); };
    c.turntableSetTurnToFace=[](void *t,bool b) { if(t) turntable(t)->setTurnToFace(b); };
    // The rest of (scale, alter/conclude, detail preload) is already in
    // SwgCuiAvatarCreationHelper::duplicateCreature and must not run twice.
    c.createCreatureLike=[](const void *p)->void * {
        const Object *const base=static_cast<const Object *>(p);
        const ObjectTemplate *const ot=base?base->getObjectTemplate():nullptr;
        Object *const object=ot?ot->createObject():nullptr;
        CreatureObject *const creature=dynamic_cast<CreatureObject *>(object);
        if(!creature) { delete object; return nullptr; }
        creature->setController(new CreatureController(creature));
        creature->endBaselines();
        return creature;
    };
    c.createPedestal=[](const std::string &name)->void * {
        Object *const object=ObjectTemplateList::createObject(name);
        if(ClientObject *const client=dynamic_cast<ClientObject *>(object)) client->endBaselines();
        return object;
    };
    u.createViewer=[]()->UIWidget * { return new CuiWidget3dObjectListViewerBound; };
    u.createObjectIcon=[](void *p)->UIWidget * {
        Object *const object=static_cast<Object *>(p);
        CuiIconViewer *const icon=object?CuiIconManager::createObjectIcon(*object,nullptr):nullptr;
        return icon?&icon->widget():nullptr;
    };
    // center only direct children; scrolling is clamped by UIWidget.
    u.volumePageCenterChild=[](UIWidget *page,UIWidget *child) {
        if(page && child && child->GetParent()==page)
            page->SetScrollLocation(UIPoint(child->GetLocation().x+(child->GetSize().x-page->GetSize().x)/2,
                                           child->GetLocation().y+(child->GetSize().y-page->GetSize().y)/2));
    };
    u.viewerGetCameraLookAtBone=[](const void *w)->std::string {
        auto *v=w?dynamic_cast<const CuiWidget3dObjectListViewer *>(static_cast<const UIWidget *>(w)):nullptr;
        UIString bone;
        if(v) v->GetProperty(CuiWidget3dObjectListViewer::PropertyName::CameraLookAtBone,bone);
        return UIUnicode::wideToNarrow(bone);
    };
    u.setMoodUi=[](void *p) { if(auto *c=p?dynamic_cast<CreatureObject *>(static_cast<Object *>(p)):nullptr) { c->setMood(0); c->setAnimationMood("ui"); } };
    u.getPedestalBoxTop=[](const void *p)->float {
        const Object *const o=static_cast<const Object *>(p);
        const Appearance *const a=o?o->getAppearance():nullptr;
        const BoxExtent *const box=a?dynamic_cast<const BoxExtent *>(a->getExtent()):nullptr;
        return box?box->getTop():std::numeric_limits<float>::quiet_NaN();
    };
    u.moveInObjectSpace=[](void *p,float x,float y,float z) { if(p) static_cast<Object *>(p)->move_o(Vector(x,y,z)); };
    u.getAppearanceTemplateName=[](const void *p)->std::string {
        const Object *const o=static_cast<const Object *>(p);
        const Appearance *const a=o?o->getAppearance():nullptr;
        const char *const name=a?a->getAppearanceTemplateName():nullptr;
        return name?name:"";
    };
    s_installed=true;
}
void CreationPreviewBindings::remove()
{
    if(!s_installed) return;
    auto &c=SwgCuiCreationHost::services(); auto &u=SwgCuiCustomizationHost::services();
    c.turntableCreate=s_creation.turntableCreate; c.turntableDestroy=s_creation.turntableDestroy;
    c.turntableArrange=s_creation.turntableArrange; c.turntableTurnTo=s_creation.turntableTurnTo;
    c.turntableUpdate=s_creation.turntableUpdate; c.turntableGetCurrentObject=s_creation.turntableGetCurrentObject;
    c.turntableSetSpacingModifier=s_creation.turntableSetSpacingModifier; c.turntableSetTurnToFace=s_creation.turntableSetTurnToFace;
    c.createCreatureLike=s_creation.createCreatureLike; c.createPedestal=s_creation.createPedestal;
    u.createViewer=s_customization.createViewer; u.createObjectIcon=s_customization.createObjectIcon;
    u.volumePageCenterChild=s_customization.volumePageCenterChild; u.viewerGetCameraLookAtBone=s_customization.viewerGetCameraLookAtBone;
    u.setMoodUi=s_customization.setMoodUi; u.getPedestalBoxTop=s_customization.getPedestalBoxTop;
    u.moveInObjectSpace=s_customization.moveInObjectSpace; u.getAppearanceTemplateName=s_customization.getAppearanceTemplateName;
    s_creation=SwgCuiCreationHost::Services(); s_customization=SwgCuiCustomizationHost::Services(); s_installed=false;
}
