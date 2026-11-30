// SharedObjectTemplate.cpp -- generated from the object template specification (see SharedObjectTemplate.h).
#include "SharedObjectTemplate.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CrcStrings.h"
#include "PortalPropertyTemplate.h"
#include "PortalPropertyTemplateList.h"
#include "SharedObjectTemplateClientData.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x358; create; registerMe
SharedObjectTemplate::SharedObjectTemplate(const std::string &filename)
: ObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedObjectTemplate::~SharedObjectTemplate()
{
}

// create function
ObjectTemplate *SharedObjectTemplate::create(const std::string &filename)
{
    return new SharedObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedObjectTemplate::tag, create);
}

Tag SharedObjectTemplate::getId() const
{
    return tag;
}

Tag SharedObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedObjectTemplate::getHighestTemplateVersion() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
        return;                 // root of the chain: nothing to do for a foreign form

    file.enterForm();
    m_templateVersion = file.getCurrentName();
    if (m_templateVersion == TemplateLoadHelpers::TAG_DERV)
    {
        const std::string baseFilename = TemplateLoadHelpers::readDerv(file);
        const ObjectTemplate *base = ObjectTemplateList::fetch(baseFilename);
        if (base == 0)
            TemplateLoadHelpers::missingBase(DataResource::getName(), baseFilename);
        setBaseTemplateFromFetch(base);
        m_templateVersion = file.getCurrentName();
    }
    // virtual call: the MOST DERIVED class answers (as in the binary), see header comment
    if (getHighestTemplateVersion() != TAG_STR("0009"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "objectName")
            m_objectName.loadFromIff(file);
        else if (name == "detailedDescription")
            m_detailedDescription.loadFromIff(file);
        else if (name == "lookAtText")
            m_lookAtText.loadFromIff(file);
        else if (name == "snapToTerrain")
            m_snapToTerrain.loadFromIff(file);
        else if (name == "containerType")
            m_containerType.loadFromIff(file);
        else if (name == "containerVolumeLimit")
            m_containerVolumeLimit.loadFromIff(file);
        else if (name == "tintPalette")
            m_tintPalette.loadFromIff(file);
        else if (name == "slotDescriptorFilename")
            m_slotDescriptorFilename.loadFromIff(file);
        else if (name == "arrangementDescriptorFilename")
            m_arrangementDescriptorFilename.loadFromIff(file);
        else if (name == "appearanceFilename")
            m_appearanceFilename.loadFromIff(file);
        else if (name == "portalLayoutFilename")
            m_portalLayoutFilename.loadFromIff(file);
        else if (name == "clientDataFile")
            m_clientDataFile.loadFromIff(file);
        else if (name == "collisionMaterialFlags")
            m_collisionMaterialFlags.loadFromIff(file);
        else if (name == "collisionMaterialPassFlags")
            m_collisionMaterialPassFlags.loadFromIff(file);
        else if (name == "collisionMaterialBlockFlags")
            m_collisionMaterialBlockFlags.loadFromIff(file);
        else if (name == "collisionActionFlags")
            m_collisionActionFlags.loadFromIff(file);
        else if (name == "collisionActionPassFlags")
            m_collisionActionPassFlags.loadFromIff(file);
        else if (name == "collisionActionBlockFlags")
            m_collisionActionBlockFlags.loadFromIff(file);
        else if (name == "scale")
            m_scale.loadFromIff(file);
        else if (name == "gameObjectType")
            m_gameObjectType.loadFromIff(file);
        else if (name == "sendToClient")
            m_sendToClient.loadFromIff(file);
        else if (name == "scaleThresholdBeforeExtentTest")
            m_scaleThresholdBeforeExtentTest.loadFromIff(file);
        else if (name == "clearFloraRadius")
            m_clearFloraRadius.loadFromIff(file);
        else if (name == "surfaceType")
            m_surfaceType.loadFromIff(file);
        else if (name == "noBuildRadius")
            m_noBuildRadius.loadFromIff(file);
        else if (name == "onlyVisibleInTools")
            m_onlyVisibleInTools.loadFromIff(file);
        else if (name == "locationReservationRadius")
            m_locationReservationRadius.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedObjectTemplate parameter form");
    TemplateLoadHelpers::exitFormChecked(file, "SharedObjectTemplate");
}

TemplateStringId SharedObjectTemplate::getObjectName() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_objectName.isLoaded())
        return base ? base->getObjectName() : TemplateAccess::missing<TemplateStringId>("objectName", DataResource::getName(), TemplateStringId());
    return m_objectName.getStringIdValue();
}

TemplateStringId SharedObjectTemplate::getDetailedDescription() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_detailedDescription.isLoaded())
        return base ? base->getDetailedDescription() : TemplateAccess::missing<TemplateStringId>("detailedDescription", DataResource::getName(), TemplateStringId());
    return m_detailedDescription.getStringIdValue();
}

TemplateStringId SharedObjectTemplate::getLookAtText() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_lookAtText.isLoaded())
        return base ? base->getLookAtText() : TemplateAccess::missing<TemplateStringId>("lookAtText", DataResource::getName(), TemplateStringId());
    return m_lookAtText.getStringIdValue();
}

bool SharedObjectTemplate::getSnapToTerrain() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_snapToTerrain.isLoaded())
        return base ? base->getSnapToTerrain() : TemplateAccess::missing<bool>("snapToTerrain", DataResource::getName(), false);
    return m_snapToTerrain.getValue();
}

// enum getter, no delta / Min / Max in the original
int SharedObjectTemplate::getContainerType() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_containerType.isLoaded())
        return base ? base->getContainerType() : TemplateAccess::missing<int>("containerType", DataResource::getName(), 0);
    return m_containerType.getValue();
}

int SharedObjectTemplate::getContainerVolumeLimit() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_containerVolumeLimit, "containerVolumeLimit", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getContainerVolumeLimit(); });
}

int SharedObjectTemplate::getContainerVolumeLimitMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_containerVolumeLimit, "containerVolumeLimit", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getContainerVolumeLimitMin(); });
}

int SharedObjectTemplate::getContainerVolumeLimitMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_containerVolumeLimit, "containerVolumeLimit", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getContainerVolumeLimitMax(); });
}

const std::string &SharedObjectTemplate::getTintPalette() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_tintPalette.isLoaded())
        return base ? base->getTintPalette() : TemplateAccess::missingString("tintPalette", DataResource::getName());
    return m_tintPalette.getValue();
}

const std::string &SharedObjectTemplate::getSlotDescriptorFilename() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_slotDescriptorFilename.isLoaded())
        return base ? base->getSlotDescriptorFilename() : TemplateAccess::missingString("slotDescriptorFilename", DataResource::getName());
    return m_slotDescriptorFilename.getValue();
}

const std::string &SharedObjectTemplate::getArrangementDescriptorFilename() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_arrangementDescriptorFilename.isLoaded())
        return base ? base->getArrangementDescriptorFilename() : TemplateAccess::missingString("arrangementDescriptorFilename", DataResource::getName());
    return m_arrangementDescriptorFilename.getValue();
}

const std::string &SharedObjectTemplate::getAppearanceFilename() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_appearanceFilename.isLoaded())
        return base ? base->getAppearanceFilename() : TemplateAccess::missingString("appearanceFilename", DataResource::getName());
    return m_appearanceFilename.getValue();
}

const std::string &SharedObjectTemplate::getPortalLayoutFilename() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_portalLayoutFilename.isLoaded())
        return base ? base->getPortalLayoutFilename() : TemplateAccess::missingString("portalLayoutFilename", DataResource::getName());
    return m_portalLayoutFilename.getValue();
}

const std::string &SharedObjectTemplate::getClientDataFile() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_clientDataFile.isLoaded())
        return base ? base->getClientDataFile() : TemplateAccess::missingString("clientDataFile", DataResource::getName());
    return m_clientDataFile.getValue();
}

int SharedObjectTemplate::getCollisionMaterialFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialFlags, "collisionMaterialFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialFlags(); });
}

int SharedObjectTemplate::getCollisionMaterialFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialFlags, "collisionMaterialFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialFlagsMin(); });
}

int SharedObjectTemplate::getCollisionMaterialFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialFlags, "collisionMaterialFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialFlagsMax(); });
}

int SharedObjectTemplate::getCollisionMaterialPassFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialPassFlags, "collisionMaterialPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialPassFlags(); });
}

int SharedObjectTemplate::getCollisionMaterialPassFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialPassFlags, "collisionMaterialPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialPassFlagsMin(); });
}

int SharedObjectTemplate::getCollisionMaterialPassFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialPassFlags, "collisionMaterialPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialPassFlagsMax(); });
}

int SharedObjectTemplate::getCollisionMaterialBlockFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialBlockFlags, "collisionMaterialBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialBlockFlags(); });
}

int SharedObjectTemplate::getCollisionMaterialBlockFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialBlockFlags, "collisionMaterialBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialBlockFlagsMin(); });
}

int SharedObjectTemplate::getCollisionMaterialBlockFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionMaterialBlockFlags, "collisionMaterialBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionMaterialBlockFlagsMax(); });
}

int SharedObjectTemplate::getCollisionActionFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionFlags, "collisionActionFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionFlags(); });
}

int SharedObjectTemplate::getCollisionActionFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionFlags, "collisionActionFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionFlagsMin(); });
}

int SharedObjectTemplate::getCollisionActionFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionFlags, "collisionActionFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionFlagsMax(); });
}

int SharedObjectTemplate::getCollisionActionPassFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionPassFlags, "collisionActionPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionPassFlags(); });
}

int SharedObjectTemplate::getCollisionActionPassFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionPassFlags, "collisionActionPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionPassFlagsMin(); });
}

int SharedObjectTemplate::getCollisionActionPassFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionPassFlags, "collisionActionPassFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionPassFlagsMax(); });
}

int SharedObjectTemplate::getCollisionActionBlockFlags() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionBlockFlags, "collisionActionBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionBlockFlags(); });
}

int SharedObjectTemplate::getCollisionActionBlockFlagsMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionBlockFlags, "collisionActionBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionBlockFlagsMin(); });
}

int SharedObjectTemplate::getCollisionActionBlockFlagsMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_collisionActionBlockFlags, "collisionActionBlockFlags", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getCollisionActionBlockFlagsMax(); });
}

float SharedObjectTemplate::getScale() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scale, "scale", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getScale(); });
}

float SharedObjectTemplate::getScaleMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scale, "scale", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getScaleMin(); });
}

float SharedObjectTemplate::getScaleMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scale, "scale", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getScaleMax(); });
}

// enum getter, no delta / Min / Max in the original
int SharedObjectTemplate::getGameObjectType() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_gameObjectType.isLoaded())
        return base ? base->getGameObjectType() : TemplateAccess::missing<int>("gameObjectType", DataResource::getName(), 0);
    return m_gameObjectType.getValue();
}

bool SharedObjectTemplate::getSendToClient() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_sendToClient.isLoaded())
        return base ? base->getSendToClient() : TemplateAccess::missing<bool>("sendToClient", DataResource::getName(), false);
    return m_sendToClient.getValue();
}

float SharedObjectTemplate::getScaleThresholdBeforeExtentTest() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scaleThresholdBeforeExtentTest, "scaleThresholdBeforeExtentTest", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getScaleThresholdBeforeExtentTest(); });
}

float SharedObjectTemplate::getScaleThresholdBeforeExtentTestMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scaleThresholdBeforeExtentTest, "scaleThresholdBeforeExtentTest", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getScaleThresholdBeforeExtentTestMin(); });
}

float SharedObjectTemplate::getScaleThresholdBeforeExtentTestMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_scaleThresholdBeforeExtentTest, "scaleThresholdBeforeExtentTest", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getScaleThresholdBeforeExtentTestMax(); });
}

float SharedObjectTemplate::getClearFloraRadius() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_clearFloraRadius, "clearFloraRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getClearFloraRadius(); });
}

float SharedObjectTemplate::getClearFloraRadiusMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_clearFloraRadius, "clearFloraRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getClearFloraRadiusMin(); });
}

float SharedObjectTemplate::getClearFloraRadiusMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_clearFloraRadius, "clearFloraRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getClearFloraRadiusMax(); });
}

// enum getter, no delta / Min / Max in the original
int SharedObjectTemplate::getSurfaceType() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_surfaceType.isLoaded())
        return base ? base->getSurfaceType() : TemplateAccess::missing<int>("surfaceType", DataResource::getName(), 0);
    return m_surfaceType.getValue();
}

float SharedObjectTemplate::getNoBuildRadius() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_noBuildRadius, "noBuildRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getNoBuildRadius(); });
}

float SharedObjectTemplate::getNoBuildRadiusMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_noBuildRadius, "noBuildRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getNoBuildRadiusMin(); });
}

float SharedObjectTemplate::getNoBuildRadiusMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_noBuildRadius, "noBuildRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getNoBuildRadiusMax(); });
}

bool SharedObjectTemplate::getOnlyVisibleInTools() const
{
    const SharedObjectTemplate *base = baseTemplate();
    if (!m_onlyVisibleInTools.isLoaded())
        return base ? base->getOnlyVisibleInTools() : TemplateAccess::missing<bool>("onlyVisibleInTools", DataResource::getName(), false);
    return m_onlyVisibleInTools.getValue();
}

float SharedObjectTemplate::getLocationReservationRadius() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_locationReservationRadius, "locationReservationRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedObjectTemplate *b) { return b->getLocationReservationRadius(); });
}

float SharedObjectTemplate::getLocationReservationRadiusMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_locationReservationRadius, "locationReservationRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedObjectTemplate *b) { return b->getLocationReservationRadiusMin(); });
}

float SharedObjectTemplate::getLocationReservationRadiusMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_locationReservationRadius, "locationReservationRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedObjectTemplate *b) { return b->getLocationReservationRadiusMax(); });
}

// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

SharedObjectTemplate *SharedObjectTemplate::asSharedObjectTemplate() { return this; }
SharedObjectTemplate const *SharedObjectTemplate::asSharedObjectTemplate() const { return this; }

// the appearance template of appearanceFilename (fetched, then preloaded: AppearanceTemplate vtable slot 3), the portal property template of
// portalLayoutFilename (PortalPropertyTemplateList::fetch, then PortalPropertyTemplate::preloadAssets) and the client data file's preloadAssets
SharedObjectTemplate::ClientAssets::ClientAssets(const SharedObjectTemplate &owner) : appearanceTemplate(nullptr), portalPropertyTemplate(nullptr)
{
    const std::string &appearanceName = owner.getAppearanceFilename();
    if (!appearanceName.empty())
    {
        appearanceTemplate = AppearanceTemplateList::fetch(appearanceName.c_str());
        appearanceTemplate->preloadAssets();
    }
    const std::string &portalLayoutName = owner.getPortalLayoutFilename();
    if (!portalLayoutName.empty())
    {
        const TemporaryCrcString portalLayoutCrc(portalLayoutName.c_str(), true);
        portalPropertyTemplate = PortalPropertyTemplateList::fetch(portalLayoutCrc);
        portalPropertyTemplate->preloadAssets();
    }
    if (owner.m_clientData)
        static_cast<const SharedObjectTemplateClientData *>(owner.m_clientData)->preloadAssets();   // vtable slot 3
}

SharedObjectTemplate::ClientAssets::~ClientAssets()
{
    if (appearanceTemplate)
        AppearanceTemplateList::release(appearanceTemplate);
    if (portalPropertyTemplate)
        portalPropertyTemplate->release();
}

// DataResource::preloadAssets; if (m_clientAssets == 0) m_clientAssets = new ClientAssets(this)
void SharedObjectTemplate::preloadAssets() const
{
    DataResource::preloadAssets();
    if (!m_clientAssets)
        m_clientAssets.reset(new ClientAssets(*this));
}

// dtor of the holder releases both templates
void SharedObjectTemplate::garbageCollect() const
{
    DataResource::garbageCollect();
    m_clientAssets.reset();
}

namespace
{
    SharedObjectTemplate::ClientDataLoader s_clientDataLoader = 0;
}

// SetupClientGame passes -> ClientDataTemplateList::fetch
void SharedObjectTemplate::setClientDataLoader(ClientDataLoader loader) { s_clientDataLoader = loader; }
SharedObjectTemplate::ClientDataLoader SharedObjectTemplate::getClientDataLoader() { return s_clientDataLoader; }

// +0x350 (ClientObject reads it)
const SharedObjectTemplateClientData *SharedObjectTemplate::getClientData() const { return static_cast<const SharedObjectTemplateClientData *>(m_clientData); }

#include "ArrangementDescriptorList.h"
#include "SlotDescriptorList.h"

// resolves slotDescriptorFilename -> m_slotDescriptor, arrangementDescriptorFilename ->
// m_arrangementDescriptor and, through the hook, clientDataFile -> m_clientData.
// SlotDescriptorList / ArrangementDescriptorList are in src/shared/container.  The client data: when the hook is set and the
// parameter (this template's or, if it did not load it, the nearest base template's) is not empty, the hook's result is kept
// at +0x350 (the template never releases it, as the original).  The base walk here notes no missing parameter.
void SharedObjectTemplate::postLoad()
{
    ObjectTemplate::postLoad();
    // the filename parameter of this template or, when it did not load it, of the nearest base template; a non empty name is fetched and kept
    // (the template never releases the descriptors, as the original).  The lists exist once SetupSharedObject has run (tests that load templates without it keep NULL).
    if (SlotDescriptorList::isInstalled())
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_slotDescriptorFilename.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_slotDescriptorFilename.getValue().empty())
            m_slotDescriptor = const_cast<SlotDescriptor *>(SlotDescriptorList::fetch(t->m_slotDescriptorFilename.getValue()));
    }
    if (ArrangementDescriptorList::isInstalled())
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_arrangementDescriptorFilename.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_arrangementDescriptorFilename.getValue().empty())
            m_arrangementDescriptor = const_cast<ArrangementDescriptor *>(ArrangementDescriptorList::fetch(t->m_arrangementDescriptorFilename.getValue()));
    }
    if (s_clientDataLoader)
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_clientDataFile.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_clientDataFile.getValue().empty())
            m_clientData = const_cast<SharedObjectTemplateClientData *>(s_clientDataLoader(t->m_clientDataFile.getValue().c_str()));
    }
    else if (m_clientDataFile.isLoaded())
        ObjectTemplateSupport::reportUnimplemented("SharedObjectTemplate::postLoad: no client data loader is set");
}

