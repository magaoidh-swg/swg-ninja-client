// SharedCreatureObjectTemplate.cpp -- generated from the object template specification; see SharedCreatureObjectTemplate.h.
#include "SharedCreatureObjectTemplate.h"
#include "DataTableManager.h"
#include "MovementTable.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x788; create; registerMe
SharedCreatureObjectTemplate::SharedCreatureObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedCreatureObjectTemplate::~SharedCreatureObjectTemplate()
{
    delete m_movementTable;
    m_movementTable = 0;
}

// create function
ObjectTemplate *SharedCreatureObjectTemplate::create(const std::string &filename)
{
    return new SharedCreatureObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedCreatureObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedCreatureObjectTemplate::tag, create);
}

Tag SharedCreatureObjectTemplate::getId() const
{
    return tag;
}

Tag SharedCreatureObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedCreatureObjectTemplate::getHighestTemplateVersion() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedCreatureObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
    {
        SharedTangibleObjectTemplate::load(file);        // not our form: let the base class try
        return;
    }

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
    if (getHighestTemplateVersion() != TAG_STR("0013"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "gender")
            m_gender.loadFromIff(file);
        else if (name == "niche")
            m_niche.loadFromIff(file);
        else if (name == "species")
            m_species.loadFromIff(file);
        else if (name == "race")
            m_race.loadFromIff(file);
        else if (name == "acceleration")
        {
            // array parameter: int32 count, then up to 2 elements; surplus elements are read and dropped
            const int listCount = file.read_int32();
            int j = 0;
            for (; j < 2 && j < listCount; ++j)
                m_acceleration[j].loadFromIff(file);
            for (; j < listCount; ++j)
            {
                FloatParam dummy;
                dummy.loadFromIff(file);
            }
        }
        else if (name == "speed")
        {
            // array parameter: int32 count, then up to 2 elements; surplus elements are read and dropped
            const int listCount = file.read_int32();
            int j = 0;
            for (; j < 2 && j < listCount; ++j)
                m_speed[j].loadFromIff(file);
            for (; j < listCount; ++j)
            {
                FloatParam dummy;
                dummy.loadFromIff(file);
            }
        }
        else if (name == "turnRate")
        {
            // array parameter: int32 count, then up to 2 elements; surplus elements are read and dropped
            const int listCount = file.read_int32();
            int j = 0;
            for (; j < 2 && j < listCount; ++j)
                m_turnRate[j].loadFromIff(file);
            for (; j < listCount; ++j)
            {
                FloatParam dummy;
                dummy.loadFromIff(file);
            }
        }
        else if (name == "animationMapFilename")
            m_animationMapFilename.loadFromIff(file);
        else if (name == "slopeModAngle")
            m_slopeModAngle.loadFromIff(file);
        else if (name == "slopeModPercent")
            m_slopeModPercent.loadFromIff(file);
        else if (name == "waterModPercent")
            m_waterModPercent.loadFromIff(file);
        else if (name == "stepHeight")
            m_stepHeight.loadFromIff(file);
        else if (name == "collisionHeight")
            m_collisionHeight.loadFromIff(file);
        else if (name == "collisionRadius")
            m_collisionRadius.loadFromIff(file);
        else if (name == "movementDatatable")
            m_movementDatatable.loadFromIff(file);
        else if (name == "postureAlignToTerrain")
        {
            // array parameter: int32 count, then up to 15 elements; surplus elements are read and dropped
            const int listCount = file.read_int32();
            int j = 0;
            for (; j < 15 && j < listCount; ++j)
                m_postureAlignToTerrain[j].loadFromIff(file);
            for (; j < listCount; ++j)
            {
                BoolParam dummy;
                dummy.loadFromIff(file);
            }
        }
        else if (name == "swimHeight")
            m_swimHeight.loadFromIff(file);
        else if (name == "warpTolerance")
            m_warpTolerance.loadFromIff(file);
        else if (name == "collisionOffsetX")
            m_collisionOffsetX.loadFromIff(file);
        else if (name == "collisionOffsetZ")
            m_collisionOffsetZ.loadFromIff(file);
        else if (name == "collisionLength")
            m_collisionLength.loadFromIff(file);
        else if (name == "cameraHeight")
            m_cameraHeight.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedCreatureObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedCreatureObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedCreatureObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedCreatureObjectTemplate");
}

// enum getter, no delta / Min / Max in the original
int SharedCreatureObjectTemplate::getGender() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_gender.isLoaded())
        return base ? base->getGender() : TemplateAccess::missing<int>("gender", DataResource::getName(), 0);
    return m_gender.getValue();
}

// enum getter, no delta / Min / Max in the original
int SharedCreatureObjectTemplate::getNiche() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_niche.isLoaded())
        return base ? base->getNiche() : TemplateAccess::missing<int>("niche", DataResource::getName(), 0);
    return m_niche.getValue();
}

// enum getter, no delta / Min / Max in the original
int SharedCreatureObjectTemplate::getSpecies() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_species.isLoaded())
        return base ? base->getSpecies() : TemplateAccess::missing<int>("species", DataResource::getName(), 0);
    return m_species.getValue();
}

// enum getter, no delta / Min / Max in the original
int SharedCreatureObjectTemplate::getRace() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_race.isLoaded())
        return base ? base->getRace() : TemplateAccess::missing<int>("race", DataResource::getName(), 0);
    return m_race.getValue();
}

float SharedCreatureObjectTemplate::getAcceleration(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("acceleration", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration[index], "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getAcceleration(index); });
}

float SharedCreatureObjectTemplate::getAccelerationMin(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("acceleration", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration[index], "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getAccelerationMin(index); });
}

float SharedCreatureObjectTemplate::getAccelerationMax(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("acceleration", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration[index], "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getAccelerationMax(index); });
}

float SharedCreatureObjectTemplate::getSpeed(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getSpeed(index); });
}

float SharedCreatureObjectTemplate::getSpeedMin(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getSpeedMin(index); });
}

float SharedCreatureObjectTemplate::getSpeedMax(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getSpeedMax(index); });
}

float SharedCreatureObjectTemplate::getTurnRate(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("turnRate", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate[index], "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getTurnRate(index); });
}

float SharedCreatureObjectTemplate::getTurnRateMin(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("turnRate", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate[index], "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getTurnRateMin(index); });
}

float SharedCreatureObjectTemplate::getTurnRateMax(int index) const
{
    if (index < 0 || index >= 2)
        return TemplateAccess::missing<float>("turnRate", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate[index], "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [index](const SharedCreatureObjectTemplate *b) { return b->getTurnRateMax(index); });
}

const std::string &SharedCreatureObjectTemplate::getAnimationMapFilename() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_animationMapFilename.isLoaded())
        return base ? base->getAnimationMapFilename() : TemplateAccess::missingString("animationMapFilename", DataResource::getName());
    return m_animationMapFilename.getValue();
}

float SharedCreatureObjectTemplate::getSlopeModAngle() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModAngle, "slopeModAngle", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModAngle(); });
}

float SharedCreatureObjectTemplate::getSlopeModAngleMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModAngle, "slopeModAngle", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModAngleMin(); });
}

float SharedCreatureObjectTemplate::getSlopeModAngleMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModAngle, "slopeModAngle", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModAngleMax(); });
}

float SharedCreatureObjectTemplate::getSlopeModPercent() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModPercent, "slopeModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModPercent(); });
}

float SharedCreatureObjectTemplate::getSlopeModPercentMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModPercent, "slopeModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModPercentMin(); });
}

float SharedCreatureObjectTemplate::getSlopeModPercentMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeModPercent, "slopeModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSlopeModPercentMax(); });
}

float SharedCreatureObjectTemplate::getWaterModPercent() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_waterModPercent, "waterModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWaterModPercent(); });
}

float SharedCreatureObjectTemplate::getWaterModPercentMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_waterModPercent, "waterModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWaterModPercentMin(); });
}

float SharedCreatureObjectTemplate::getWaterModPercentMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_waterModPercent, "waterModPercent", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWaterModPercentMax(); });
}

float SharedCreatureObjectTemplate::getStepHeight() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_stepHeight, "stepHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getStepHeight(); });
}

float SharedCreatureObjectTemplate::getStepHeightMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_stepHeight, "stepHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getStepHeightMin(); });
}

float SharedCreatureObjectTemplate::getStepHeightMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_stepHeight, "stepHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getStepHeightMax(); });
}

float SharedCreatureObjectTemplate::getCollisionHeight() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionHeight, "collisionHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionHeight(); });
}

float SharedCreatureObjectTemplate::getCollisionHeightMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionHeight, "collisionHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionHeightMin(); });
}

float SharedCreatureObjectTemplate::getCollisionHeightMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionHeight, "collisionHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionHeightMax(); });
}

float SharedCreatureObjectTemplate::getCollisionRadius() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionRadius, "collisionRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionRadius(); });
}

float SharedCreatureObjectTemplate::getCollisionRadiusMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionRadius, "collisionRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionRadiusMin(); });
}

float SharedCreatureObjectTemplate::getCollisionRadiusMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionRadius, "collisionRadius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionRadiusMax(); });
}

const std::string &SharedCreatureObjectTemplate::getMovementDatatable() const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (!m_movementDatatable.isLoaded())
        return base ? base->getMovementDatatable() : TemplateAccess::missingString("movementDatatable", DataResource::getName());
    return m_movementDatatable.getValue();
}

bool SharedCreatureObjectTemplate::getPostureAlignToTerrain(int index) const
{
    const SharedCreatureObjectTemplate *base = baseTemplate();
    if (index < 0 || index >= 15)
        return TemplateAccess::missing<bool>("postureAlignToTerrain", DataResource::getName(), false);
    if (!m_postureAlignToTerrain[index].isLoaded())
        return base ? base->getPostureAlignToTerrain(index) : TemplateAccess::missing<bool>("postureAlignToTerrain", DataResource::getName(), false);
    return m_postureAlignToTerrain[index].getValue();
}

float SharedCreatureObjectTemplate::getSwimHeight() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_swimHeight, "swimHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSwimHeight(); });
}

float SharedCreatureObjectTemplate::getSwimHeightMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_swimHeight, "swimHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSwimHeightMin(); });
}

float SharedCreatureObjectTemplate::getSwimHeightMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_swimHeight, "swimHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getSwimHeightMax(); });
}

float SharedCreatureObjectTemplate::getWarpTolerance() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_warpTolerance, "warpTolerance", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWarpTolerance(); });
}

float SharedCreatureObjectTemplate::getWarpToleranceMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_warpTolerance, "warpTolerance", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWarpToleranceMin(); });
}

float SharedCreatureObjectTemplate::getWarpToleranceMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_warpTolerance, "warpTolerance", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getWarpToleranceMax(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetX() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetX, "collisionOffsetX", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetX(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetXMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetX, "collisionOffsetX", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetXMin(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetXMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetX, "collisionOffsetX", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetXMax(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetZ() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetZ, "collisionOffsetZ", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetZ(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetZMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetZ, "collisionOffsetZ", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetZMin(); });
}

float SharedCreatureObjectTemplate::getCollisionOffsetZMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionOffsetZ, "collisionOffsetZ", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionOffsetZMax(); });
}

float SharedCreatureObjectTemplate::getCollisionLength() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionLength, "collisionLength", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionLength(); });
}

float SharedCreatureObjectTemplate::getCollisionLengthMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionLength, "collisionLength", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionLengthMin(); });
}

float SharedCreatureObjectTemplate::getCollisionLengthMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_collisionLength, "collisionLength", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCollisionLengthMax(); });
}

float SharedCreatureObjectTemplate::getCameraHeight() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cameraHeight, "cameraHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCameraHeight(); });
}

float SharedCreatureObjectTemplate::getCameraHeightMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cameraHeight, "cameraHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCameraHeightMin(); });
}

float SharedCreatureObjectTemplate::getCameraHeightMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cameraHeight, "cameraHeight", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedCreatureObjectTemplate *b) { return b->getCameraHeightMax(); });
}

// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

// SharedTangibleObjectTemplate::postLoad, then m_movementTable = new MovementTable(getMovementDatatable, the template's name
// (DataResource::getName)).  The original constructs it whatever the file name is (MovementTable's constructor is Fatal on a table it cannot open); here a template
// without a movement datatable (the base chain names none), or a process without a DataTableManager, keeps no table and logs UNIMPLEMENTED once.
void SharedCreatureObjectTemplate::postLoad()
{
    SharedTangibleObjectTemplate::postLoad();
    delete m_movementTable;
    m_movementTable = 0;
    const std::string &datatable = getMovementDatatable();
    if (datatable.empty() || !DataTableManager::isInstalled())
    {
        ObjectTemplateSupport::reportUnimplemented("SharedCreatureObjectTemplate::postLoad: no MovementTable (the template names no movement datatable, or the DataTableManager is not installed)");
        return;
    }
    m_movementTable = new MovementTable(datatable, DataResource::getName());
}

void SharedCreatureObjectTemplate::createCustomizationData(Object *) const
{
    ObjectTemplateSupport::reportUnimplemented("SharedCreatureObjectTemplate::createCustomizationData: needs Object and CustomizationData");
}

