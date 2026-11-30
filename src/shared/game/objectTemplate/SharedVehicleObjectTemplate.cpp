// SharedVehicleObjectTemplate.cpp -- generated from the object template specification; see SharedVehicleObjectTemplate.h.
#include "SharedVehicleObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x518; create; registerMe
SharedVehicleObjectTemplate::SharedVehicleObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedVehicleObjectTemplate::~SharedVehicleObjectTemplate()
{
}

// create function
ObjectTemplate *SharedVehicleObjectTemplate::create(const std::string &filename)
{
    return new SharedVehicleObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedVehicleObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedVehicleObjectTemplate::tag, create);
}

Tag SharedVehicleObjectTemplate::getId() const
{
    return tag;
}

Tag SharedVehicleObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedVehicleObjectTemplate::getHighestTemplateVersion() const
{
    const SharedVehicleObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedVehicleObjectTemplate::load(Iff &file)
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
    if (getHighestTemplateVersion() != TAG_STR("0000"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "speed")
        {
            // array parameter: int32 count, then up to 5 elements; surplus elements are read and dropped
            const int listCount = file.read_int32();
            int j = 0;
            for (; j < 5 && j < listCount; ++j)
                m_speed[j].loadFromIff(file);
            for (; j < listCount; ++j)
            {
                FloatParam dummy;
                dummy.loadFromIff(file);
            }
        }
        else if (name == "slopeAversion")
            m_slopeAversion.loadFromIff(file);
        else if (name == "hoverValue")
            m_hoverValue.loadFromIff(file);
        else if (name == "turnRate")
            m_turnRate.loadFromIff(file);
        else if (name == "maxVelocity")
            m_maxVelocity.loadFromIff(file);
        else if (name == "acceleration")
            m_acceleration.loadFromIff(file);
        else if (name == "braking")
            m_braking.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedVehicleObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedVehicleObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedVehicleObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedVehicleObjectTemplate");
}

float SharedVehicleObjectTemplate::getSpeed(int index) const
{
    if (index < 0 || index >= 5)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [index](const SharedVehicleObjectTemplate *b) { return b->getSpeed(index); });
}

float SharedVehicleObjectTemplate::getSpeedMin(int index) const
{
    if (index < 0 || index >= 5)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [index](const SharedVehicleObjectTemplate *b) { return b->getSpeedMin(index); });
}

float SharedVehicleObjectTemplate::getSpeedMax(int index) const
{
    if (index < 0 || index >= 5)
        return TemplateAccess::missing<float>("speed", DataResource::getName(), 0.0f);
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_speed[index], "speed", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [index](const SharedVehicleObjectTemplate *b) { return b->getSpeedMax(index); });
}

float SharedVehicleObjectTemplate::getSlopeAversion() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeAversion, "slopeAversion", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getSlopeAversion(); });
}

float SharedVehicleObjectTemplate::getSlopeAversionMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeAversion, "slopeAversion", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getSlopeAversionMin(); });
}

float SharedVehicleObjectTemplate::getSlopeAversionMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_slopeAversion, "slopeAversion", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getSlopeAversionMax(); });
}

float SharedVehicleObjectTemplate::getHoverValue() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_hoverValue, "hoverValue", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getHoverValue(); });
}

float SharedVehicleObjectTemplate::getHoverValueMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_hoverValue, "hoverValue", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getHoverValueMin(); });
}

float SharedVehicleObjectTemplate::getHoverValueMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_hoverValue, "hoverValue", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getHoverValueMax(); });
}

float SharedVehicleObjectTemplate::getTurnRate() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate, "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getTurnRate(); });
}

float SharedVehicleObjectTemplate::getTurnRateMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate, "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getTurnRateMin(); });
}

float SharedVehicleObjectTemplate::getTurnRateMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_turnRate, "turnRate", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getTurnRateMax(); });
}

float SharedVehicleObjectTemplate::getMaxVelocity() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_maxVelocity, "maxVelocity", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getMaxVelocity(); });
}

float SharedVehicleObjectTemplate::getMaxVelocityMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_maxVelocity, "maxVelocity", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getMaxVelocityMin(); });
}

float SharedVehicleObjectTemplate::getMaxVelocityMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_maxVelocity, "maxVelocity", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getMaxVelocityMax(); });
}

float SharedVehicleObjectTemplate::getAcceleration() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration, "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getAcceleration(); });
}

float SharedVehicleObjectTemplate::getAccelerationMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration, "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getAccelerationMin(); });
}

float SharedVehicleObjectTemplate::getAccelerationMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_acceleration, "acceleration", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getAccelerationMax(); });
}

float SharedVehicleObjectTemplate::getBraking() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_braking, "braking", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getBraking(); });
}

float SharedVehicleObjectTemplate::getBrakingMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_braking, "braking", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getBrakingMin(); });
}

float SharedVehicleObjectTemplate::getBrakingMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_braking, "braking", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedVehicleObjectTemplate *b) { return b->getBrakingMax(); });
}

