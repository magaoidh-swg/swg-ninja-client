// CuiAvatarViewerBindings.cpp -- see CuiAvatarViewerBindings.h.
#include "CuiAvatarViewerBindings.h"

#include "AlterScheduler.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "Container.h"
#include "CreatureController.h"
#include "ClientImageDesignerManager.h"
#include "CreatureArchive.h"
#include "CreatureObject.h"
#include "CustomizationData.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Iff.h"
#include "Log.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "SharedObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiLoginHost.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "TreeFile.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
    const TreeFile *s_files = nullptr;

    // ---- handles: Object * behind void * ------------------------------------------------------------------------------------------------------------------
    Object *obj(void *p) { return static_cast<Object *>(p); }
    const Object *cobj(const void *p) { return static_cast<const Object *>(p); }
    CreatureObject *creature(void *p) { return p ? dynamic_cast<CreatureObject *>(obj(p)) : nullptr; }
    const CreatureObject *ccreature(const void *p) { return p ? dynamic_cast<const CreatureObject *>(cobj(p)) : nullptr; }
    ClientObject *clientObject(void *p) { return p ? dynamic_cast<ClientObject *>(obj(p)) : nullptr; }
    TangibleObject *tangible(void *p) { return p ? dynamic_cast<TangibleObject *>(obj(p)) : nullptr; }
    void *handle(Object *o) { return o; }

    // the viewer handle of the screens is the UIWidget *
    CuiWidget3dObjectListViewer *viewer(void *p) { return p ? dynamic_cast<CuiWidget3dObjectListViewer *>(static_cast<UIWidget *>(p)) : nullptr; }
    const CuiWidget3dObjectListViewer *cviewer(const void *p) { return p ? dynamic_cast<const CuiWidget3dObjectListViewer *>(static_cast<const UIWidget *>(p)) : nullptr; }
    CuiWidget3dObjectListViewer *viewer(UIWidget &w) { return dynamic_cast<CuiWidget3dObjectListViewer *>(&w); }

    // ---- the objects -----------------------------------------------------------------------------------------------------------------------------------------
    void *createObjectByName(const std::string &name)                                    // fetch, createObject, release
    {
        return name.empty() ? nullptr : handle(ObjectTemplateList::createObject(name));
    }

    void endBaselinesOf(void *o)                                                         // vtable +0x7c
    {
        if (ClientObject *const c = clientObject(o))
            c->endBaselines();
    }

    void destroyObject(void *o)                                                          // the deleting destructor (vtable +0)
    {
        delete obj(o);
    }

    // AlterScheduler::removeObject, then the deleting destructor
    void removeAndDestroyObject(void *o)
    {
        if (Object *const object = obj(o))
        {
            (void)AlterScheduler::removeObject(*object);
            delete object;
        }
    }

    SkeletalAppearance2 *skeletalOf(Object *object)                                      // object +0x28 appearance, vtable +0x74 / +0x78 asSkeletalAppearance2
    {
        Appearance *const appearance = object ? object->getAppearance() : nullptr;
        return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
    }

    // appearance vtable +0x78 asSkeletalAppearance2, then (the count) and (isDetailLevelAvailable) for every level: this builds the meshes of all detail
    // levels now, so the viewer does not draw an empty skeleton while they stream in
    void preloadDetailLevelsOf(void *o)
    {
        SkeletalAppearance2 *const skeletal = skeletalOf(obj(o));
        if (!skeletal)
            return;
        const int count = skeletal->getDetailLevelCount();
        for (int i = 0; i < count; ++i)
            skeletal->isDetailLevelAvailable(i);
    }

    // isDetailLevelAvailable for every level of `skeletal` (all of them are asked, so every level starts loading); false when one is not available yet
    bool allLevelsAvailable(SkeletalAppearance2 &skeletal)
    {
        bool available = true;
        const int count = skeletal.getDetailLevelCount();
        for (int i = 0; i < count; ++i)
            if (!skeletal.isDetailLevelAvailable(i))
                available = false;
        return available;
    }

    // SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable: every object of the creature's container (+0x88; the worn items) and the creature itself; when all
    // are available the creature's own appearance is rebuilt (rebuildIfDirtyAndAvailable)
    bool areAllDetailLevelsAvailableOf(void *o)
    {
        Object *const object = obj(o);
        if (!object)
            return true;
        bool available = true;
        if (const Container *const container = static_cast<const Container *>(static_cast<const Object *>(object)->getContainerProperty()))   // +0x88
        {
            for (ContainerConstIterator it = container->begin(); it != container->end(); ++it)
            {
                SkeletalAppearance2 *const skeletal = skeletalOf((*it).getObject());
                if (skeletal && !allLevelsAvailable(*skeletal))
                    available = false;
            }
        }
        if (SkeletalAppearance2 *const skeletal = skeletalOf(object))
        {
            if (!allLevelsAvailable(*skeletal))
                available = false;
            if (available)
                (void)skeletal->rebuildIfDirtyAndAvailable();
        }
        return available;
    }

    // customization
    bool readCustomization(const void *o, std::string &out)
    {
        const Object *const object = cobj(o);
        CustomizationData *const data = object ? TangibleCustomization::fetchCustomizationData(*object) : nullptr;
        if (!data)
            return false;
        out = data->writeLocalDataToString();
        data->release();
        return true;
    }

    void writeCustomization(void *o, const std::string &customization)
    {
        if (TangibleObject *const t = tangible(o))
            t->setAppearanceData(customization);
    }

    // The object's CustomizationDataProperty data (one reference) + loadLocalDataFromString + release: the string goes straight into the
    // customization data (the object's appearance data field is not touched, unlike setAppearanceData); `onlyNonEmpty` is the `begin != end` test of the wearable loop
    void loadCustomization(void *o, const std::string &customization, bool onlyNonEmpty)
    {
        const Object *const object = cobj(o);
        CustomizationData *const data = object ? TangibleCustomization::fetchCustomizationData(*object) : nullptr;
        if (!data)
            return;
        if (!onlyNonEmpty || !customization.empty())
            data->loadLocalDataFromString(customization);
        data->release();
    }

    // ---- equipment ---------------------------------------------------------------------------------------------------------------------------------------------
    SlottedContainer *slottedContainerOf(Object *object)
    {
        return object ? static_cast<SlottedContainer *>(object->getSlottedContainerProperty()) : nullptr;
    }

    // ContainerInterface::transfer without a player (the local path): arrangement check, mayAdd, then add with the transfer flag set.
    // The source container steps (find the item's container, remove it from there) are no-ops for the freshly created items of the preview (no
    // source) and are not reproduced; a failed add after mayAdd is a Fatal in the original ("Checks to add an item succeeded ...") and a false return here.
    bool transferToSlot(Object &owner, Object &item, int arrangement)
    {
        if (arrangement < 0)
        {
            Warning("Invaid arrangement index in transferItemToSlottedContainer");
            return false;
        }
        SlottedContainer *const slotted = slottedContainerOf(&owner);
        if (!slotted)
        {
            Warning("This destination is not a slot container!!");
            return false;
        }
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (!slotted->mayAdd(item, arrangement, error))
            return false;
        ClientObject *const client = dynamic_cast<ClientObject *>(&item);
        if (client)
            client->setTransferInProgress(false);
        const bool added = slotted->add(item, arrangement, error);
        if (client)
            client->setTransferInProgress(false);
        return added;
    }

    // the object in the named slot of a creature (ContainerInterface::getObjectInSlot / CreatureObject for "hair"); null when the creature has none
    void *objectInSlot(void *owner, const char *slotName)
    {
        CreatureObject *const c = creature(owner);
        return c ? handle(c->getObjectInSlot(slotName)) : nullptr;
    }

    // after the customization copy: the wearable data of `src` is turned into new objects of `dst` (SceneCreateObjectByCrc without the network: a client side network
    // id, endBaselines vtable +0x7c, the appearance data of the entry loaded into the customization data when not empty,
    // SlottedContainer::add with the arrangement of the entry; an unknown template crc is a Warning and ends the whole copy), then the customization of the hair in
    // the "hair" slot is loaded into the copy's hair
    void copyClothes(void *src, void *dst)
    {
        CreatureObject *const from = creature(src);
        CreatureObject *const to = creature(dst);
        if (!from || !to)
            return;
        const std::vector<WearableEntry> entries = from->getWearableData();
        for (std::vector<WearableEntry>::const_iterator i = entries.begin(); i != entries.end(); ++i)
        {
            SlottedContainer *const container = slottedContainerOf(to);
            const ObjectTemplateList::ConstCharCrcString name = ObjectTemplateList::lookUp(i->objectTemplate);
            if (name.isEmpty())
            {
                Warning("SceneCreateObjectByCrc crc %08x was not found in object template list", i->objectTemplate);
                return;
            }
            void *const created = createObjectByName(name.text);
            if (!created)
                continue;
            obj(created)->setNetworkId(ClientImageDesignerManager::getNextClientNetworkId());
            endBaselinesOf(created);
            loadCustomization(created, i->appearanceData, true);
            if (container)
            {
                Container::ContainerErrorCode error = Container::CEC_Success;
                (void)container->add(*obj(created), i->arrangement, error);
            }
        }
        void *const srcHair = objectInSlot(src, "hair");
        void *const dstHair = objectInSlot(dst, "hair");
        if (srcHair && dstHair)
        {
            std::string hairCustomization;
            if (readCustomization(srcHair, hairCustomization))
                loadCustomization(dstHair, hairCustomization, false);
        }
    }

    // ITEM: create the cached item, apply its customization, transfer it into the creature's slot
    bool equipWornItem(void *c, const SwgCuiLoginHost::Services::WornItem &item)
    {
        Object *const owner = obj(c);
        void *const created = createObjectByName(item.templateName);
        if (!created)
        {
            Warning("Unable to create cached inventory object '%s'", item.templateName.c_str());
            return true;                                                                 // the original goes on with the next item
        }
        if (!dynamic_cast<TangibleObject *>(obj(created)))
        {
            Warning("Cached inventory object '%s' is not tangible", item.templateName.c_str());
            destroyObject(created);
            return true;
        }
        endBaselinesOf(created);
        writeCustomization(created, item.customization);
        if (!transferToSlot(*owner, *obj(created), item.arrangement))
        {
            destroyObject(created);                                                      // vtable +0 (1); the caller (CuiCachedAvatarManager) logs the Warning
            return false;
        }
        return true;
    }

    // WEAR: the creature's container contents with their current arrangement
    std::vector<SwgCuiLoginHost::Services::WornItem> wornItems(void *c)
    {
        std::vector<SwgCuiLoginHost::Services::WornItem> result;
        SlottedContainer *const slotted = slottedContainerOf(obj(c));
        if (!slotted)
            return result;
        for (ContainerIterator it = slotted->begin(); it != slotted->end(); ++it)
        {
            Object *const item = (*it).getObject();
            if (!item || !dynamic_cast<TangibleObject *>(item))
                continue;
            const SlottedContainmentProperty *const containment =
                static_cast<const SlottedContainmentProperty *>(item->getProperty(SlottedContainmentProperty::getClassPropertyId()));
            SwgCuiLoginHost::Services::WornItem w;
            w.templateName = item->getObjectTemplateName();
            readCustomization(item, w.customization);
            w.arrangement = containment ? containment->getCurrentArrangement() : -1;
            result.push_back(w);
        }
        return result;
    }

    // the default loadout (CuiCharacterLoadoutManager reads creation/default_pc_equipment.iff, looks the species up, equips it)
    typedef std::vector<std::pair<int, std::string> > LoadoutItems;                       // ITEM chunk: int32 (kept, not used), string template
    std::map<std::string, LoadoutItems> s_loadouts;
    bool s_loadoutsLoaded = false;
    const char *const kLoadoutFile = "creation/default_pc_equipment.iff";

    bool loadLoadoutFile()
    {
        if (!s_files)
            return false;
        std::vector<uint8_t> bytes;
        if (!s_files->open(kLoadoutFile, bytes))
        {
            Warning("Specified equipment loadout file '%s' could not be opened.", kLoadoutFile);
            return false;
        }
        try
        {
            Iff iff(bytes);
            if (!iff.enterForm(0x4c4f4551))                                               // 'LOEQ'
            {
                Warning("equipment loadout file '%s' no LOEQ form found.", kLoadoutFile);
                return false;
            }
            if (!iff.enterForm(0x30303030))                                               // '0000'
            {
                Warning("equipment loadout file '%s' no 0000 form found.", kLoadoutFile);
                return false;
            }
            int forms = 0;
            s_loadouts.clear();
            s_loadoutsLoaded = true;                                                      // the map exists from here on: a later failure is not retried
                                                                                          // and the lookups use what was read
            while (iff.enterForm(0x50544d50))                                             // 'PTMP'
            {
                std::string name;
                if (iff.enterChunk(0x4e414d45))                                           // 'NAME'
                {
                    name = iff.read_string();
                    iff.exitChunk();
                }
                if (name.empty())
                {
                    Warning("equipment loadout file '%s' empty player template string in PTMP form %d.", kLoadoutFile, forms);
                    return false;
                }
                LoadoutItems items;
                while (iff.enterChunk(0x4954454d))                                        // 'ITEM'
                {
                    const int32_t arrangement = iff.read_int32();
                    items.push_back(std::make_pair(static_cast<int>(arrangement), iff.read_string()));
                    iff.exitChunk();
                }
                s_loadouts.insert(std::make_pair(name, items));                           // map insert: the first PTMP of a name wins
                iff.exitForm();
                ++forms;
            }
            if (forms == 0)
            {
                Warning("equipment loadout file '%s' contained no PTMP forms.", kLoadoutFile);
                return false;
            }
        }
        catch (...)
        {
            Warning("Specified equipment loadout file '%s' could not be opened.", kLoadoutFile);
            return false;
        }
        return true;
    }
}

namespace CuiAvatarViewerBindings
{
    void setFiles(const TreeFile *files)
    {
        s_files = files;
        s_loadoutsLoaded = false;
        s_loadouts.clear();
    }

    bool setupLoadout(void *c)
    {
        Object *const owner = obj(c);
        if (!owner)
            return false;
        if (!s_loadoutsLoaded)
        {
            if (!loadLoadoutFile())
            {
                Warning("Unable to initialize loadout equipment from file '%s'", kLoadoutFile);
                return false;
            }
            s_loadoutsLoaded = true;
        }
        const std::string templateName = owner->getObjectTemplateName();
        const std::map<std::string, LoadoutItems>::const_iterator found = s_loadouts.find(templateName);
        if (found == s_loadouts.end())
        {
            Warning("Unable to find default loadout for player template '%s'", templateName.c_str());
            return false;
        }
        int equipped = 0;
        for (size_t i = 0; i < found->second.size(); ++i)
        {
            const std::string &itemTemplate = found->second[i].second;
            void *const created = createObjectByName(itemTemplate);
            if (!created)
            {
                Warning("Invalid equipment template: '%s'", itemTemplate.c_str());
                continue;
            }
            endBaselinesOf(created);                                                      // vtable +0x7c
            if (slottedContainerOf(owner))
            {
                int arrangement = -1;
                Container::ContainerErrorCode error = Container::CEC_Success;
                if (!slottedContainerOf(owner)->getFirstUnoccupiedArrangement(*obj(created), arrangement, error) || !transferToSlot(*owner, *obj(created), arrangement))
                {
                    Warning("Unable to equip item: '%s'", obj(created)->getObjectTemplateName());
                    return false;
                }
                ++equipped;
            }
        }
        Log::write("CuiAvatarViewerBindings: default loadout of %s: %d of %u items equipped", templateName.c_str(), equipped, static_cast<unsigned>(found->second.size()));
        return true;
    }

    void bindLoginHost()
    {
        SwgCuiLoginHost::Services &h = SwgCuiLoginHost::services();

        // CuiLoginManager::createCreature
        h.createObject = &createObjectByName;
        h.asCreatureObject = [](void *o) -> void * { return o ? handle(dynamic_cast<CreatureObject *>(obj(o))) : nullptr; };
        h.createDefaultController = [](void *c) { if (ClientObject *const co = clientObject(c)) co->createDefaultController(); };   // vtable +0x80
        h.endBaselines = &endBaselinesOf;
        h.setCreatureName = [](void *c, const Unicode::String &name) { if (CreatureObject *const cr = creature(c)) cr->setObjectName(name); };
        h.preloadDetailLevels = &preloadDetailLevelsOf;
        h.setupLoadout = [](void *c) { setupLoadout(c); };
        h.destroyAvatarCreature = &removeAndDestroyObject;
        h.destroyObject = &removeAndDestroyObject;                                        // the deleting destructor (not a creature)

        // the CuiCachedAvatarManager hooks
        h.getObjectTemplateName = [](void *c) -> std::string { return c ? obj(c)->getObjectTemplateName() : std::string(); };
        h.getCreatureName = [](void *c) -> Unicode::String {                              // SwgCuiAvatarSelection finds the avatar by this name
            const ClientObject *const co = c ? dynamic_cast<const ClientObject *>(obj(c)) : nullptr;
            return co ? co->getLocalizedName() : Unicode::String();
        };
        h.getCustomizationData = [](void *c) -> std::string { std::string s; readCustomization(c, s); return s; };
        h.setCustomizationData = [](void *c, const std::string &s) { writeCustomization(c, s); };
        h.getWornItems = &wornItems;
        h.equipWornItem = &equipWornItem;

        // the avatar page's viewer (SwgCuiAvatarSelection): CuiWidget3dObjectListViewer
        h.viewerSetObject = [](UIWidget &w, void *c) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) if (c) v->addObject(obj(c)); };
        // the original calls setCameraForceTarget(viewer, true), recomputeZoom(viewer), setCameraForceTarget(viewer, false)
        h.viewerSetPaused = [](UIWidget &w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraForceTarget(b); };
        h.viewerUpdateOnce = [](UIWidget &w) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->recomputeZoom(); };
        h.viewerClear = [](UIWidget &w) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->clearObjects(); };
        h.viewerSetDisabled = [](UIWidget &w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setPaused(b); };
        h.viewerGetCameraPitch = [](UIWidget &w) -> float { CuiWidget3dObjectListViewer *const v = viewer(w); return v ? v->getCameraPitch() : 0.0f; };   // +0x128
        h.viewerGetCameraYaw = [](UIWidget &w) -> float { CuiWidget3dObjectListViewer *const v = viewer(w); return v ? v->getCameraYaw() : 0.0f; };       // +0x124
        h.viewerSetCameraPitch = [](UIWidget &w, float pitch) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraPitch(pitch); };
        h.viewerSetCameraYaw = [](UIWidget &w, float yaw) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraYaw(yaw, true); };
    }

    void bindCreationHosts()
    {
        SwgCuiCreationHost::Services &c = SwgCuiCreationHost::services();
        SwgCuiCustomizationHost::Services &u = SwgCuiCustomizationHost::services();

        // ---- CreatureObject (SwgCuiCreationHost) ---------------------------------------------------------------------------------------------------------
        c.getObjectTemplateName = [](const void *o) -> std::string { return o ? cobj(o)->getObjectTemplateName() : std::string(); };
        c.getObjectName = [](const void *o) -> Unicode::String {
            const ClientObject *const co = o ? dynamic_cast<const ClientObject *>(cobj(o)) : nullptr;
            return co ? co->getObjectName() : Unicode::String();
        };
        c.setObjectName = [](void *o, const Unicode::String &name) { if (ClientObject *const co = clientObject(o)) co->setObjectName(name); };
        c.getScaleFactor = [](const void *o) -> float { const CreatureObject *const cr = ccreature(o); return cr ? cr->getScaleFactor() : 1.0f; };
        c.setScaleFactor = [](void *o, float scale) { if (CreatureObject *const cr = creature(o)) cr->setScaleFactor(scale); };
        c.getCustomization = [](const void *o, std::string &s) { return readCustomization(o, s); };
        c.setCustomization = [](void *o, const std::string &s) { writeCustomization(o, s); };
        c.alterCreature = [](void *o, float seconds) -> bool { Object *const object = obj(o); return object && object->alter(seconds) != 0.0f; };       // vtable +0x10
        c.concludeCreature = [](void *o) { if (Object *const object = obj(o)) object->conclude(); };                                                      // vtable +0x14
        c.destroyCreature = &destroyObject;                                                                                                              // vtable +0
        c.destroyObject = &destroyObject;
        c.copyObjectScale = [](void *dst, const void *src) { if (dst && src) obj(dst)->setScale(cobj(src)->getScale()); };
        c.resetRotateTranslate = [](void *o) { if (Object *const object = obj(o)) object->resetRotateTranslate_o2p(); };
        c.getAppearanceSphereRadius = [](const void *o) -> float { return o ? cobj(o)->getAppearanceSphereRadius() : 0.0f; };
        // alone: the callers (SwgCuiAvatarCreation::createPlayerModel, SwgCuiAvatarSetupProf) attach the controller and end the baselines
        // themselves or not at all (followed by dynamic_cast<CreatureObject *>).  The original leaks an object that is not a creature; it is deleted here.
        c.createCreature = [](const std::string &name) -> void * {
            void *const created = createObjectByName(name);
            if (created && !creature(created)) { destroyObject(created); return nullptr; }
            return created;
        };
        c.areAllDetailLevelsAvailable = &areAllDetailLevelsAvailableOf;
        c.getHairObject = [](const void *o) -> void * { return objectInSlot(const_cast<void *>(o), "hair"); };
        c.copyClothes = &copyClothes;                                                                                                                    // wearable data loop + hair customization
        c.assignClientNetworkId = [](void *o) { if (Object *const object = obj(o)) object->setNetworkId(ClientImageDesignerManager::getNextClientNetworkId()); };
        c.loadCustomization = [](void *o, const std::string &s) { loadCustomization(o, s, false); };

        // ---- CuiWidget3dObjectListViewer (SwgCuiCreationHost) ---------------------------------------------------------------------------------------------
        c.viewerAddObject = [](void *w, void *o) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) if (o) v->addObject(obj(o)); };
        c.viewerRemoveObject = [](void *w, void *o) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) if (o) v->removeObject(obj(o)); };
        c.viewerClearObjects = [](void *w) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->clearObjects(); };
        c.viewerSetPaused = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setPaused(b); };
        c.viewerSetViewDirty = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setViewDirty(b); };
        c.viewerSetCameraForceTarget = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraForceTarget(b); };
        c.viewerRecomputeZoom = [](void *w) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->recomputeZoom(); };
        c.viewerSetCameraLookAt = [](void *w, float x, float y, float z) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraLookAt(Vector(x, y, z), true); };
        c.viewerSetCameraLodBias = [](void *w, float bias) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraLodBias(bias); };
        c.viewerSetCameraLodBiasOverride = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraLodBiasOverride(b); };
        c.viewerSetCameraPitch = [](void *w, float pitch) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraPitch(pitch); };
        c.viewerGetObjectAt = [](void *w, const SwgCuiCreationHost::Point &p) -> void * {
            CuiWidget3dObjectListViewer *const v = viewer(w);
            return v ? handle(v->pickObject(UIPoint(p.x, p.y))) : nullptr;
        };

        // ---- CuiWidget3dObjectListViewer (SwgCuiCustomizationHost) ----------------------------------------------------------------------------------------
        u.isViewerWidget = [](const UIBaseObject *w) { return w && dynamic_cast<const CuiWidget3dObjectListViewer *>(w) != nullptr; };
        u.viewerGetLastObject = [](const void *w) -> void * { const CuiWidget3dObjectListViewer *const v = cviewer(w); return v ? handle(v->getLastObject()) : nullptr; };
        u.viewerGetCameraPitch = [](const void *w) -> float { const CuiWidget3dObjectListViewer *const v = cviewer(w); return v ? v->getCameraPitch() : 0.0f; };
        u.viewerGetCameraYaw = [](const void *w) -> float { const CuiWidget3dObjectListViewer *const v = cviewer(w); return v ? v->getCameraYaw() : 0.0f; };
        u.viewerSetCameraYaw = [](void *w, float yaw, bool stop) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraYaw(yaw, stop); };
        u.viewerSetCameraYawTarget = [](void *w, float yaw, bool stop) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraTargetYaw(yaw, stop); };
        u.viewerSetAutoZoomOutOnly = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setAutoZoomOutOnly(b); };
        u.viewerSetCameraZoomInWhileTurn = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraZoomInWhileTurn(b); };
        u.viewerSetCameraTransformToObj = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraTransformToObj(b); };
        u.viewerSetCameraCompensateScale = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraCompensateScale(b); };
        u.viewerSetCameraLookAtBoneDirty = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraDirty(b); };
        u.viewerSetAlterObjects = [](void *w, bool b) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setAlterObjects(b); };
        u.viewerSetCameraLookAtBone = [](void *w, const std::string &bone) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setCameraLookAtBone(bone); };
        u.viewerSetFitDistanceFactor = [](void *w, float f) { if (CuiWidget3dObjectListViewer *const v = viewer(w)) v->setFitDistanceFactor(f); };
        u.isCreature = [](void *o) { return creature(o) != nullptr; };
        u.createObject = &createObjectByName;
        u.endBaselines = &endBaselinesOf;
        u.getNetworkId = [](const void *o) { return cobj(o)->getNetworkId(); };
        u.getLocalizedName = [](const void *o) -> Unicode::String {
            const ClientObject *const co = o ? dynamic_cast<const ClientObject *>(cobj(o)) : nullptr;
            return co ? co->getLocalizedName() : Unicode::String();
        };
        u.hasAppearance = [](const void *o) { return o && cobj(o)->getAppearance() != nullptr; };                                                           // object +0x28 != null
        u.preloadDetailLevels = [](void *o, bool setHighest) {
            preloadDetailLevelsOf(o);
            if (setHighest)
                if (SkeletalAppearance2 *const skeletal = skeletalOf(obj(o)))
                    skeletal->setDetailLevel(0);                                                                                                            // after the loop
        };
        u.setupLoadout = [](void *o) { setupLoadout(o); };
        // dynamic_cast<SharedObjectTemplate *> of the object template (+0x10), getScaleMin / getScaleMax
        u.getScaleRange = [](const void *o, float &scaleMin, float &scaleMax) -> bool {
            const SharedObjectTemplate *const shared = o ? dynamic_cast<const SharedObjectTemplate *>(cobj(o)->getObjectTemplate()) : nullptr;
            if (!shared)
                return false;
            scaleMin = shared->getScaleMin();
            scaleMax = shared->getScaleMax();
            return true;
        };
        u.attachCreatureController = [](void *o) { if (Object *const object = obj(o)) object->setController(new CreatureController(object)); };
        u.getSlottedContainer = [](void *o) -> void * { return slottedContainerOf(obj(o)); };
        u.getObjectInSlot = [](void *o, const std::string &slot) -> void * { return objectInSlot(o, slot.c_str()); };
        u.assignClientNetworkId = [](void *o) { if (Object *const object = obj(o)) object->setNetworkId(ClientImageDesignerManager::getNextClientNetworkId()); };
        u.slottedRemove = [](void *container, void *item) -> bool {                                                                                       // vtable +0x2c
            SlottedContainer *const slotted = static_cast<SlottedContainer *>(container);
            Container::ContainerErrorCode error = Container::CEC_Success;
            return slotted && item && slotted->remove(*obj(item), error);
        };
        u.slottedGetFirstUnoccupiedArrangement = [](void *container, void *item, int &arrangement) -> bool {
            SlottedContainer *const slotted = static_cast<SlottedContainer *>(container);
            Container::ContainerErrorCode error = Container::CEC_Success;
            return slotted && item && slotted->getFirstUnoccupiedArrangement(*obj(item), arrangement, error);
        };
        u.slottedAdd = [](void *container, void *item, int arrangement) {
            SlottedContainer *const slotted = static_cast<SlottedContainer *>(container);
            Container::ContainerErrorCode error = Container::CEC_Success;
            if (slotted && item)
                (void)slotted->add(*obj(item), arrangement, error);
        };
    }

    std::vector<std::string> getUnboundCreationHooks()
    {
        std::vector<std::string> missing;
        const auto &c=SwgCuiCreationHost::services();
        const auto &u=SwgCuiCustomizationHost::services();
#define REQUIRE(host, name, field) if (!(host).field) missing.push_back(name "::" #field)
        REQUIRE(c, "SwgCuiCreationHost", getObjectTemplateName); REQUIRE(c, "SwgCuiCreationHost", getObjectName); REQUIRE(c, "SwgCuiCreationHost", setObjectName);
        REQUIRE(c, "SwgCuiCreationHost", getScaleFactor); REQUIRE(c, "SwgCuiCreationHost", setScaleFactor); REQUIRE(c, "SwgCuiCreationHost", getCustomization);
        REQUIRE(c, "SwgCuiCreationHost", setCustomization); REQUIRE(c, "SwgCuiCreationHost", getHairObject); REQUIRE(c, "SwgCuiCreationHost", copyHair);
        REQUIRE(c, "SwgCuiCreationHost", createCreatureLike); REQUIRE(c, "SwgCuiCreationHost", alterCreature); REQUIRE(c, "SwgCuiCreationHost", concludeCreature);
        REQUIRE(c, "SwgCuiCreationHost", areAllDetailLevelsAvailable); REQUIRE(c, "SwgCuiCreationHost", destroyCreature); REQUIRE(c, "SwgCuiCreationHost", createCreatureWatcher);
        REQUIRE(c, "SwgCuiCreationHost", getWatchedCreature); REQUIRE(c, "SwgCuiCreationHost", destroyCreatureWatcher); REQUIRE(c, "SwgCuiCreationHost", copyObjectScale);
        REQUIRE(c, "SwgCuiCreationHost", resetRotateTranslate); REQUIRE(c, "SwgCuiCreationHost", getAppearanceSphereRadius); REQUIRE(c, "SwgCuiCreationHost", createCreature);
        REQUIRE(c, "SwgCuiCreationHost", setupPlayer); REQUIRE(c, "SwgCuiCreationHost", getSkillNames); REQUIRE(c, "SwgCuiCreationHost", getAttribute);
        REQUIRE(c, "SwgCuiCreationHost", createPedestal); REQUIRE(c, "SwgCuiCreationHost", destroyObject); REQUIRE(c, "SwgCuiCreationHost", copyClothes);
        REQUIRE(c, "SwgCuiCreationHost", assignClientNetworkId); REQUIRE(c, "SwgCuiCreationHost", loadCustomization);
        REQUIRE(c, "SwgCuiCreationHost", isAdminEnabled); REQUIRE(c, "SwgCuiCreationHost", findPlayerObject); REQUIRE(c, "SwgCuiCreationHost", isNetworkIdValid);
        REQUIRE(c, "SwgCuiCreationHost", getPlayerCreature); REQUIRE(c, "SwgCuiCreationHost", getCreatureNetworkId); REQUIRE(c, "SwgCuiCreationHost", setCreatureNetworkId);
        REQUIRE(c, "SwgCuiCreationHost", getCreatureLocalizedName); REQUIRE(c, "SwgCuiCreationHost", playerHaveBiography); REQUIRE(c, "SwgCuiCreationHost", playerGetBiography);
        REQUIRE(c, "SwgCuiCreationHost", playerSetHaveBiography); REQUIRE(c, "SwgCuiCreationHost", enqueueCommandTarget); REQUIRE(c, "SwgCuiCreationHost", creatureWidgetCreate);
        REQUIRE(c, "SwgCuiCreationHost", creatureWidgetRelease); REQUIRE(c, "SwgCuiCreationHost", creatureWidgetActivate); REQUIRE(c, "SwgCuiCreationHost", creatureWidgetDeactivate);
        REQUIRE(c, "SwgCuiCreationHost", creatureWidgetUpdate); REQUIRE(c, "SwgCuiCreationHost", creatureWidgetSetPageVisible); REQUIRE(c, "SwgCuiCreationHost", creatureAttributesSetFlag);
        REQUIRE(c, "SwgCuiCreationHost", viewerAddObject); REQUIRE(c, "SwgCuiCreationHost", viewerRemoveObject); REQUIRE(c, "SwgCuiCreationHost", viewerClearObjects);
        REQUIRE(c, "SwgCuiCreationHost", viewerSetPaused); REQUIRE(c, "SwgCuiCreationHost", viewerSetViewDirty); REQUIRE(c, "SwgCuiCreationHost", viewerSetCameraForceTarget);
        REQUIRE(c, "SwgCuiCreationHost", viewerRecomputeZoom); REQUIRE(c, "SwgCuiCreationHost", viewerSetCameraLookAt); REQUIRE(c, "SwgCuiCreationHost", viewerSetCameraLodBias);
        REQUIRE(c, "SwgCuiCreationHost", viewerSetCameraLodBiasOverride); REQUIRE(c, "SwgCuiCreationHost", viewerSetCameraPitch); REQUIRE(c, "SwgCuiCreationHost", viewerGetObjectAt);
        REQUIRE(c, "SwgCuiCreationHost", turntableCreate); REQUIRE(c, "SwgCuiCreationHost", turntableDestroy); REQUIRE(c, "SwgCuiCreationHost", turntableArrange);
        REQUIRE(c, "SwgCuiCreationHost", turntableTurnTo); REQUIRE(c, "SwgCuiCreationHost", turntableUpdate); REQUIRE(c, "SwgCuiCreationHost", turntableGetCurrentObject);
        REQUIRE(c, "SwgCuiCreationHost", turntableSetSpacingModifier); REQUIRE(c, "SwgCuiCreationHost", turntableSetTurnToFace); REQUIRE(c, "SwgCuiCreationHost", findRandomEmote);
        REQUIRE(c, "SwgCuiCreationHost", playEmote); REQUIRE(c, "SwgCuiCreationHost", getProfessionNames); REQUIRE(c, "SwgCuiCreationHost", professionSkillExists);
        REQUIRE(c, "SwgCuiCreationHost", localizeSkillName); REQUIRE(c, "SwgCuiCreationHost", localizeSkillDescription); REQUIRE(c, "SwgCuiCreationHost", getStartingLocations);
        REQUIRE(c, "SwgCuiCreationHost", createPlanetObject); REQUIRE(c, "SwgCuiCreationHost", getPlanetName); REQUIRE(c, "SwgCuiCreationHost", getPlanetLocalizedName);
        REQUIRE(c, "SwgCuiCreationHost", getPlanetLocalizedDescription); REQUIRE(c, "SwgCuiCreationHost", getDefaultStartLocation); REQUIRE(c, "SwgCuiCreationHost", getPlayerName);
        REQUIRE(c, "SwgCuiCreationHost", getUseNewbieTutorial); REQUIRE(c, "SwgCuiCreationHost", setUseNewbieTutorial); REQUIRE(c, "SwgCuiCreationHost", enqueueCommand);
        REQUIRE(c, "SwgCuiCreationHost", getCentralServerName); REQUIRE(c, "SwgCuiCreationHost", startScene); REQUIRE(c, "SwgCuiCreationHost", activateCurrentHud);
        REQUIRE(c, "SwgCuiCreationHost", exitGame); REQUIRE(c, "SwgCuiCreationHost", hasScene); REQUIRE(c, "SwgCuiCreationHost", activateMediator);
        REQUIRE(c, "SwgCuiCreationHost", getElapsedSeconds); REQUIRE(c, "SwgCuiCreationHost", sleepMs); REQUIRE(c, "SwgCuiCreationHost", isMusicPlaying);
        REQUIRE(c, "SwgCuiCreationHost", stopMusicSound); REQUIRE(c, "SwgCuiCreationHost", audioAlter); REQUIRE(c, "SwgCuiCreationHost", restartMainMusic);
        REQUIRE(c, "SwgCuiCreationHost", randomReal);
        REQUIRE(u, "SwgCuiCustomizationHost", isViewerWidget); REQUIRE(u, "SwgCuiCustomizationHost", viewerGetLastObject); REQUIRE(u, "SwgCuiCustomizationHost", viewerGetCameraPitch);
        REQUIRE(u, "SwgCuiCustomizationHost", viewerGetCameraYaw); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraYaw); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraYawTarget);
        REQUIRE(u, "SwgCuiCustomizationHost", viewerSetAutoZoomOutOnly); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraZoomInWhileTurn); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraTransformToObj);
        REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraCompensateScale); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraLookAtBoneDirty); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetAlterObjects);
        REQUIRE(u, "SwgCuiCustomizationHost", viewerSetCameraLookAtBone); REQUIRE(u, "SwgCuiCustomizationHost", viewerGetCameraLookAtBone); REQUIRE(u, "SwgCuiCustomizationHost", viewerSetFitDistanceFactor);
        REQUIRE(u, "SwgCuiCustomizationHost", createViewer); REQUIRE(u, "SwgCuiCustomizationHost", createObjectIcon); REQUIRE(u, "SwgCuiCustomizationHost", volumePageCenterChild);
        REQUIRE(u, "SwgCuiCustomizationHost", fetchCustomizationData); REQUIRE(u, "SwgCuiCustomizationHost", isCreature); REQUIRE(u, "SwgCuiCustomizationHost", setMoodUi);
        REQUIRE(u, "SwgCuiCustomizationHost", getPedestalBoxTop); REQUIRE(u, "SwgCuiCustomizationHost", moveInObjectSpace); REQUIRE(u, "SwgCuiCustomizationHost", getNetworkId);
        REQUIRE(u, "SwgCuiCustomizationHost", getLocalizedName); REQUIRE(u, "SwgCuiCustomizationHost", getAppearanceTemplateName); REQUIRE(u, "SwgCuiCustomizationHost", hasAppearance);
        REQUIRE(u, "SwgCuiCustomizationHost", createObject); REQUIRE(u, "SwgCuiCustomizationHost", assignClientNetworkId); REQUIRE(u, "SwgCuiCustomizationHost", endBaselines);
        REQUIRE(u, "SwgCuiCustomizationHost", preloadDetailLevels); REQUIRE(u, "SwgCuiCustomizationHost", getObjectInSlot); REQUIRE(u, "SwgCuiCustomizationHost", getSlottedContainer);
        REQUIRE(u, "SwgCuiCustomizationHost", slottedRemove); REQUIRE(u, "SwgCuiCustomizationHost", slottedGetFirstUnoccupiedArrangement); REQUIRE(u, "SwgCuiCustomizationHost", slottedAdd);
        REQUIRE(u, "SwgCuiCustomizationHost", getScaleRange); REQUIRE(u, "SwgCuiCustomizationHost", attachCreatureController); REQUIRE(u, "SwgCuiCustomizationHost", loadHairStyles);
        REQUIRE(u, "SwgCuiCustomizationHost", setupDefaultHair); REQUIRE(u, "SwgCuiCustomizationHost", setupLoadout); REQUIRE(u, "SwgCuiCustomizationHost", getCharacterCreationLoadoutsEnabled);
        REQUIRE(u, "SwgCuiCustomizationHost", createCustomizationGroup); REQUIRE(u, "SwgCuiCustomizationHost", randomizeGroup); REQUIRE(u, "SwgCuiCustomizationHost", groupIncrementTarget);
        REQUIRE(u, "SwgCuiCustomizationHost", morphUpdate); REQUIRE(u, "SwgCuiCustomizationHost", setupPaletteColumnData); REQUIRE(u, "SwgCuiCustomizationHost", getSkillStatisticModifiers);
        REQUIRE(u, "SwgCuiCustomizationHost", localizeSkillModName); REQUIRE(u, "SwgCuiCustomizationHost", playSound); REQUIRE(u, "SwgCuiCustomizationHost", getGameFeatureBits);
        REQUIRE(u, "SwgCuiCustomizationHost", canCreateCharacter);
        if (!u.pickerPaletteValuesForPicker && !u.pickerPaletteValues) missing.push_back("SwgCuiCustomizationHost::pickerPaletteValuesForPicker");
#undef REQUIRE
        return missing;
    }
}
