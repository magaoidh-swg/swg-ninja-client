// TemplateParameter.cpp -- see TemplateParameter.h for the file format.
#include "TemplateParameter.h"
#include "X87Precision.h"

// ================================================================================================================
// IntegerParam
IntegerParam::IntegerParam() : m_dataDeltaType(' ') {}
IntegerParam::~IntegerParam() {}

TemplateBase<int, int> *IntegerParam::createNewParam() { return new IntegerParam; }

int IntegerParam::getMinValue() const
{
    switch (m_dataType)
    {
        case SINGLE:   return m_dataSingle;
        case RANGE:    return m_data.range->min_value;
        case DIE_ROLL: return m_data.dieRoll->base + m_data.dieRoll->num_dice;
        default: break;
    }
    ObjectTemplateSupport::reportLoadProblem("IntegerParam::getMinValue on a param without min value");
    return 0;
}

int IntegerParam::getMaxValue() const
{
    switch (m_dataType)
    {
        case SINGLE:   return m_dataSingle;
        case RANGE:    return m_data.range->max_value;
        case DIE_ROLL: return m_data.dieRoll->base + m_data.dieRoll->num_dice * m_data.dieRoll->die_sides;
        default: break;
    }
    ObjectTemplateSupport::reportLoadProblem("IntegerParam::getMaxValue on a param without max value");
    return 0;
}

// random % (max - min + 1) + min (signed idiv)
int IntegerParam::getRange() const
{
    return ObjectTemplateSupport::randomInt(m_data.range->min_value, m_data.range->max_value);
}

// base + sum over numDice of (1 + random % dieSides)
int IntegerParam::getDieRoll() const
{
    int result = m_data.dieRoll->base;
    for (int i = 0; i < m_data.dieRoll->num_dice; ++i)
        result += ObjectTemplateSupport::randomInt(1, m_data.dieRoll->die_sides);
    return result;
}

void IntegerParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    m_dataDeltaType = (char)file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            setValue(file.read_int32());
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case RANGE:
        {
            const int32_t lo = file.read_int32();
            const int32_t hi = file.read_int32();
            setValue(lo, hi);
            break;
        }
        case DIE_ROLL:
        {
            const int32_t n = file.read_int32();
            const int32_t s = file.read_int32();
            const int32_t b = file.read_int32();
            setValue(n, s, b);
            break;
        }
        case NONE:
            cleanData();
            break;
        default:
            unknownType("integer", dataType);
            break;
    }
}

// ================================================================================================================
// FloatParam
FloatParam::FloatParam() : m_dataDeltaType(' ') {}
FloatParam::~FloatParam() {}

TemplateBase<float, float> *FloatParam::createNewParam() { return new FloatParam; }

float FloatParam::getMinValue() const
{
    if (m_dataType == SINGLE) return m_dataSingle;
    if (m_dataType == RANGE) return m_data.range->min_value;
    ObjectTemplateSupport::reportLoadProblem("FloatParam::getMinValue on a param without min value");
    return 0.0f;
}

float FloatParam::getMaxValue() const
{
    if (m_dataType == SINGLE) return m_dataSingle;
    if (m_dataType == RANGE) return m_data.range->max_value;
    ObjectTemplateSupport::reportLoadProblem("FloatParam::getMaxValue on a param without max value");
    return 0.0f;
}

// fild random; fld max; fsub min; fmulp; fmul 4.656613e-10; fadd min -- x87 register values, each operation rounded to
// the precision control (X87::Rounder: 24 bits in the retail client, 53 in the tests), rounded to float by the caller's store.
float FloatParam::getRange() const
{
    const float lo = m_data.range->min_value, hi = m_data.range->max_value;
    const X87::Rounder q;
    const double r = static_cast<double>(ObjectTemplateSupport::randomRaw());
    // fild of the 31 bit draw: the product is rounded once from its exact value (Rounder::mul)
    return static_cast<float>(q(q(q.mul(q(static_cast<double>(hi) - lo), r) * 4.656613e-10f) + lo));
}

void FloatParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    m_dataDeltaType = (char)file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            setValue(file.read_float());
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case RANGE:
        {
            const float lo = file.read_float();
            const float hi = file.read_float();
            setValue(lo, hi);
            break;
        }
        case NONE:
            cleanData();
            break;
        default:
            unknownType("float", dataType);
            break;
    }
}

// ================================================================================================================
// BoolParam
BoolParam::BoolParam() {}
BoolParam::~BoolParam() {}
TemplateBase<bool, bool> *BoolParam::createNewParam() { return new BoolParam; }

void BoolParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            setValue(file.read_uint8() != 0);
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case NONE:
            cleanData();
            break;
        default:
            unknownType("bool", dataType);
            break;
    }
}

// ================================================================================================================
// StringParam
StringParam::StringParam() {}
StringParam::~StringParam() {}
TemplateBase<std::string, const std::string &> *StringParam::createNewParam() { return new StringParam; }
void StringParam::cleanSingleParam() { m_dataSingle.clear(); }

void StringParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    switch (dataType)
    {
        case SINGLE:
        {
            std::string s = file.read_string();
            // A string that looks like a template name (>= 7 chars, ends in ".iff") has back slashes replaced by '/'.
            if (s.size() >= 7 && s.compare(s.size() - 4, 4, ".iff") == 0)
                for (size_t i = 0; i < s.size(); ++i)
                    if (s[i] == '\\') s[i] = '/';
            setValue(s);
            break;
        }
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case NONE:
            cleanData();
            break;
        default:
            unknownType("string", dataType);
            break;
    }
}

// ================================================================================================================
// VectorParam
VectorParam::VectorParam() {}
VectorParam::~VectorParam() {}
TemplateBase<VectorParamData, const VectorParamData &> *VectorParam::createNewParam() { return new VectorParam; }

void VectorParam::cleanSingleParam()
{
    m_dataSingle.x.cleanData();
    m_dataSingle.y.cleanData();
    m_dataSingle.z.cleanData();
    m_dataSingle.radius.cleanData();
}

void VectorParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            if (m_dataType == WEIGHTED_LIST) cleanData();
            m_dataType = SINGLE;
            m_dataSingle.ignoreY = file.read_uint8() != 0;
            m_dataSingle.x.loadFromIff(file);
            if (!m_dataSingle.ignoreY) m_dataSingle.y.loadFromIff(file);
            m_dataSingle.z.loadFromIff(file);
            m_dataSingle.radius.loadFromIff(file);
            m_loaded = true;
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case NONE:
            cleanData();
            break;
        default:
            unknownType("vector", dataType);
            break;
    }
}

// ================================================================================================================
// StringIdParam
StringIdParam::StringIdParam() {}
StringIdParam::~StringIdParam() {}
TemplateBase<StringIdParamData, const StringIdParamData &> *StringIdParam::createNewParam() { return new StringIdParam; }

void StringIdParam::cleanSingleParam()
{
    m_dataSingle.table.cleanData();
    m_dataSingle.index.cleanData();
}

TemplateStringId StringIdParam::getStringIdValue() const
{
    TemplateStringId r;
    if (m_dataType == SINGLE)
    {
        r.table = m_dataSingle.table.getValue();
        r.index = m_dataSingle.index.getValue();
    }
    else if (m_dataType == WEIGHTED_LIST && m_data.weightedList)
    {
        int weight = ObjectTemplateSupport::randomInt(1, 100);
        for (size_t i = 0; i < m_data.weightedList->size(); ++i)
        {
            weight -= (*m_data.weightedList)[i].weight;
            if (weight <= 0)
                return static_cast<const StringIdParam *>((*m_data.weightedList)[i].value)->getStringIdValue();
        }
    }
    return r;
}

void StringIdParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            // the original builds a temporary StringIdParamData, loads table then index, then setValue(copy)
            cleanData();
            m_dataType = SINGLE;
            m_dataSingle.table.loadFromIff(file);
            m_dataSingle.index.loadFromIff(file);
            m_loaded = true;
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case NONE:
            cleanData();
            break;
        default:
            unknownType("stringId", dataType);
            break;
    }
}

// ================================================================================================================
// TriggerVolumeParam
TriggerVolumeParam::TriggerVolumeParam() {}
TriggerVolumeParam::~TriggerVolumeParam() {}
TemplateBase<TriggerVolumeParamData, const TriggerVolumeParamData &> *TriggerVolumeParam::createNewParam() { return new TriggerVolumeParam; }

void TriggerVolumeParam::cleanSingleParam()
{
    m_dataSingle.name.cleanData();
    m_dataSingle.radius.cleanData();
}

TriggerVolumeData TriggerVolumeParam::getTriggerVolumeValue() const
{
    TriggerVolumeData r;
    if (m_dataType == SINGLE)
    {
        r.name = m_dataSingle.name.getValue();
        r.radius = m_dataSingle.radius.getValue();
    }
    else if (m_dataType == WEIGHTED_LIST && m_data.weightedList)
    {
        int weight = ObjectTemplateSupport::randomInt(1, 100);
        for (size_t i = 0; i < m_data.weightedList->size(); ++i)
        {
            weight -= (*m_data.weightedList)[i].weight;
            if (weight <= 0)
                return static_cast<const TriggerVolumeParam *>((*m_data.weightedList)[i].value)->getTriggerVolumeValue();
        }
    }
    return r;
}

void TriggerVolumeParam::loadFromIff(Iff &file)
{
    const int dataType = file.read_int8();
    switch (dataType)
    {
        case SINGLE:
            cleanData();
            m_dataType = SINGLE;
            m_dataSingle.name.loadFromIff(file);
            m_dataSingle.radius.loadFromIff(file);
            m_loaded = true;
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        case NONE:
            cleanData();
            break;
        default:
            unknownType("triggerVolume", dataType);
            break;
    }
}

// ================================================================================================================
// DynamicVariableParamData / DynamicVariableParam
DynamicVariableParamData::DynamicVariableParamData()
: m_type(UNKNOWN), m_iparam(0), m_fparam(0), m_sparam(0), m_lparam(0)
{
}

DynamicVariableParamData::~DynamicVariableParamData()
{
    clean();
}

void DynamicVariableParamData::clean()
{
    switch (m_type)
    {
        case INTEGER: delete m_iparam; m_iparam = 0; break;
        case FLOAT:   delete m_fparam; m_fparam = 0; break;
        case STRING:  delete m_sparam; m_sparam = 0; break;
        case LIST:
            if (m_lparam)
            {
                for (size_t i = 0; i < m_lparam->size(); ++i) delete (*m_lparam)[i];
                delete m_lparam;
                m_lparam = 0;
            }
            break;
        default: break;
    }
    m_name.clear();
    m_type = UNKNOWN;
}

// name (string), int8 type, then Integer/Float/String param or int32 count + nested data
void DynamicVariableParamData::loadFromIff(Iff &file)
{
    clean();
    m_name = file.read_string();
    const int type = file.read_int8();
    switch (type)
    {
        case INTEGER: m_type = INTEGER; m_iparam = new IntegerParam; m_iparam->loadFromIff(file); break;
        case FLOAT:   m_type = FLOAT;   m_fparam = new FloatParam;   m_fparam->loadFromIff(file); break;
        case STRING:  m_type = STRING;  m_sparam = new StringParam;  m_sparam->loadFromIff(file); break;
        case LIST:
        {
            m_type = LIST;
            m_lparam = new std::vector<DynamicVariableParamData *>;
            const int32_t count = file.read_int32();
            for (int i = 0; i < count; ++i)
            {
                DynamicVariableParamData *d = new DynamicVariableParamData;
                d->loadFromIff(file);
                m_lparam->push_back(d);
            }
            break;
        }
        default:
            ObjectTemplateSupport::reportLoadProblem("read unknown DynamicVariable type " + std::to_string(type));
            break;
    }
}

DynamicVariableParam::DynamicVariableParam() : m_extendBaseList(false)
{
    m_dataType = SINGLE;
}
DynamicVariableParam::~DynamicVariableParam() {}
TemplateBase<DynamicVariableParamData, const DynamicVariableParamData &> *DynamicVariableParam::createNewParam() { return new DynamicVariableParam; }
void DynamicVariableParam::cleanSingleParam() { m_dataSingle.clean(); }

// bool extendBaseList, int8 dataType; NONE -> empty list (loaded); SINGLE -> data; WEIGHTED_LIST
void DynamicVariableParam::loadFromIff(Iff &file)
{
    m_extendBaseList = file.read_uint8() != 0;
    const int dataType = file.read_int8();
    if (dataType == NONE)
    {
        cleanData();
        m_loaded = true;
        return;
    }
    m_dataType = (DataTypeId)dataType;
    switch (dataType)
    {
        case SINGLE:
            m_dataSingle.loadFromIff(file);
            m_loaded = true;
            break;
        case WEIGHTED_LIST:
            setValue(new WeightedList);
            loadWeightedListFromIff(file);
            break;
        default:
            m_dataType = NONE;
            unknownType("DynamicVariable", dataType);
            break;
    }
}
