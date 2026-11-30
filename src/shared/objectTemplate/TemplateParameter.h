// TemplateParameter.h -- TemplateBase<> and the simple template parameter types used by every ObjectTemplate.
//
// Original classes (every vtable: slot0 = loadFromIff, slot1 = saveToIff, slot2 = deleting dtor, slot3 = cleanSingleParam,
//   slot4 = createNewParam): IntegerParam, FloatParam, BoolParam, StringParam, VectorParam(Data), StringIdParam,
//   TriggerVolumeParam, DynamicVariableParam(Data).
//   Layout of the original (x86): TemplateBase<> = { vptr +0, DataType single +4, int dataType +8,
//     union data* +0xc, bool loaded +0x10 } (0x14 bytes for 4-byte DataType); IntegerParam/FloatParam add char
//     deltaType at +0x14 (size 0x18); BoolParam is 0x14 bytes.  The in-memory layout of the String/Vector/... based
//     classes is not reproduced (MSVC std::string differs from STLport).
//   File format: a parameter is stored
//   as   int8 dataType {0 NONE, 1 SINGLE, 2 WEIGHTED_LIST, 3 RANGE, 4 DIE_ROLL}
//        [Integer/Float only: int8 deltaType (' ', '+' or '-')]
//        SINGLE: value | RANGE: min,max | DIE_ROLL(Integer): numDice,dieSides,base |
//        WEIGHTED_LIST: int32 count, then count * { int32 weight, <param of the same type> }.
#ifndef SWG_SHARED_TEMPLATEPARAMETER_H
#define SWG_SHARED_TEMPLATEPARAMETER_H

#include "Iff.h"
#include "ObjectTemplateSupport.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// ----------------------------------------------------------------------------------------------------------------
template <class DataType, class ReturnType>
class TemplateBase
{
public:
    struct WeightedValue
    {
        TemplateBase<DataType, ReturnType> *value;
        int weight;
    };
    typedef std::vector<WeightedValue> WeightedList;

    struct Range  { DataType min_value; DataType max_value; };
    struct DieRoll { DataType num_dice; DataType die_sides; DataType base; };

    enum DataTypeId { NONE, SINGLE, WEIGHTED_LIST, RANGE, DIE_ROLL };

    DataTypeId getType() const { return m_dataType; }
    bool isLoaded() const { return m_loaded; }

    virtual void loadFromIff(Iff &file) = 0;

    // TemplateBase::cleanData (inlined in the original)
    void cleanData()
    {
        switch (m_dataType)
        {
            case SINGLE:        cleanSingleParam(); break;
            case WEIGHTED_LIST:
                if (m_data.weightedList)
                {
                    for (size_t i = 0; i < m_data.weightedList->size(); ++i) delete (*m_data.weightedList)[i].value;
                    delete m_data.weightedList;
                    m_data.weightedList = 0;
                }
                break;
            case RANGE:         delete m_data.range;   m_data.range = 0;   break;
            case DIE_ROLL:      delete m_data.dieRoll; m_data.dieRoll = 0; break;
            case NONE: default: break;
        }
        m_dataType = NONE;
        m_loaded = false;
    }

    // Random selection for WEIGHTED_LIST, exactly as TemplateBase::getValue: roll 1..100, subtract weights.
    ReturnType getValue() const
    {
        switch (m_dataType)
        {
            case SINGLE:        return getSingle();
            case WEIGHTED_LIST:
            {
                int weight = ObjectTemplateSupport::randomInt(1, 100);
                if (m_data.weightedList)
                    for (size_t i = 0; i < m_data.weightedList->size(); ++i)
                    {
                        weight -= (*m_data.weightedList)[i].weight;
                        if (weight <= 0) return (*m_data.weightedList)[i].value->getValue();
                    }
                ObjectTemplateSupport::reportLoadProblem("TemplateBase::getValue: weighted list does not total 100");
                break;
            }
            case RANGE:         return getRange();
            case DIE_ROLL:      return getDieRoll();
            case NONE: default:
                ObjectTemplateSupport::reportLoadProblem("TemplateBase::getValue: parameter has no value");
                break;
        }
        return dummy();
    }

    const Range *getRawRange() const { return m_dataType == RANGE ? m_data.range : 0; }
    const DieRoll *getRawDieRoll() const { return m_dataType == DIE_ROLL ? m_data.dieRoll : 0; }
    const WeightedList *getRawWeightedList() const { return m_dataType == WEIGHTED_LIST ? m_data.weightedList : 0; }

    void setValue(const DataType &value) { cleanData(); m_dataType = SINGLE; m_dataSingle = value; m_loaded = true; }
    void setValue(WeightedList *list) { cleanData(); m_dataType = WEIGHTED_LIST; m_data.weightedList = list; m_loaded = true; }
    void setValue(const DataType &minV, const DataType &maxV)
    {
        cleanData();
        m_dataType = RANGE;
        m_data.range = new Range;
        m_data.range->min_value = minV;
        m_data.range->max_value = maxV;
        m_loaded = true;
    }
    void setValue(const DataType &numDice, const DataType &dieSides, const DataType &base)
    {
        cleanData();
        m_dataType = DIE_ROLL;
        m_data.dieRoll = new DieRoll;
        m_data.dieRoll->num_dice = numDice;
        m_data.dieRoll->die_sides = dieSides;
        m_data.dieRoll->base = base;
        m_loaded = true;
    }

protected:
    TemplateBase() : m_dataSingle(), m_dataType(NONE), m_loaded(false) { m_data.range = 0; }
    virtual ~TemplateBase() { cleanData(); }
    TemplateBase(const TemplateBase &);
    TemplateBase &operator=(const TemplateBase &);

    virtual void cleanSingleParam() {}
    virtual TemplateBase<DataType, ReturnType> *createNewParam() = 0;
    virtual ReturnType getSingle() const { return m_dataSingle; }
    virtual ReturnType getRange() const { return dummy(); }
    virtual ReturnType getDieRoll() const { return dummy(); }
    static const DataType &dummy() { static DataType d; return d; }

    // TemplateBase::loadWeightedListFromIff -- count, then weight + param per entry
    void loadWeightedListFromIff(Iff &file)
    {
        const int32_t count = file.read_int32();
        if (count <= 0) return;
        for (int i = 0; i < count; ++i)
        {
            WeightedValue wv;
            wv.weight = file.read_int32();
            wv.value = createNewParam();
            wv.value->loadFromIff(file);
            m_data.weightedList->push_back(wv);
        }
        m_loaded = true;
    }

    static void unknownType(const char *what, int type)
    {
        ObjectTemplateSupport::reportLoadProblem(std::string("loaded unknown data type ") + std::to_string(type) + " for template " + what + " param");
    }

    DataType   m_dataSingle;
    DataTypeId m_dataType;
    union
    {
        Range        *range;
        DieRoll      *dieRoll;
        WeightedList *weightedList;
    } m_data;
    bool m_loaded;
};

// ----------------------------------------------------------------------------------------------------------------
class IntegerParam : public TemplateBase<int, int>
{
public:
    IntegerParam();
    virtual ~IntegerParam();
    virtual void loadFromIff(Iff &file);
    char getDeltaType() const { return m_dataDeltaType; }
    void setDeltaType(char t) { m_dataDeltaType = t; }
    int getMinValue() const;
    int getMaxValue() const;
    const DieRoll *getDieRollStruct() const { return getRawDieRoll(); }
    const Range *getRangeStruct() const { return getRawRange(); }
protected:
    virtual TemplateBase<int, int> *createNewParam();
    virtual int getRange() const;
    virtual int getDieRoll() const;
private:
    char m_dataDeltaType;
};

class FloatParam : public TemplateBase<float, float>
{
public:
    FloatParam();
    virtual ~FloatParam();
    virtual void loadFromIff(Iff &file);
    char getDeltaType() const { return m_dataDeltaType; }
    void setDeltaType(char t) { m_dataDeltaType = t; }
    float getMinValue() const;
    float getMaxValue() const;
    const Range *getRangeStruct() const { return getRawRange(); }
protected:
    virtual TemplateBase<float, float> *createNewParam();
    virtual float getRange() const;
private:
    char m_dataDeltaType;
};

class BoolParam : public TemplateBase<bool, bool>
{
public:
    BoolParam();
    virtual ~BoolParam();
    virtual void loadFromIff(Iff &file);
protected:
    virtual TemplateBase<bool, bool> *createNewParam();
};

class StringParam : public TemplateBase<std::string, const std::string &>
{
public:
    StringParam();
    virtual ~StringParam();
    virtual void loadFromIff(Iff &file);
protected:
    virtual void cleanSingleParam();
    virtual TemplateBase<std::string, const std::string &> *createNewParam();
};

struct VectorParamData
{
    bool ignoreY;
    FloatParam x, y, z, radius;
    VectorParamData() : ignoreY(false) {}
    // VectorParamData::adjustVector -- needs the engine Vector class; templated so this library does not depend on one.
    template <class V> void adjustVector(V &pos) const;
private:
    VectorParamData(const VectorParamData &);
    VectorParamData &operator=(const VectorParamData &);
};

class VectorParam : public TemplateBase<VectorParamData, const VectorParamData &>
{
public:
    VectorParam();
    virtual ~VectorParam();
    virtual void loadFromIff(Iff &file);
protected:
    virtual void cleanSingleParam();
    virtual TemplateBase<VectorParamData, const VectorParamData &> *createNewParam();
};

// StringId (table, index) -- value type returned by StringIdParam::getValue. (The engine StringId class is
// src/shared/localization/StringId.h; this is the plain pair.)
struct TemplateStringId
{
    std::string table;
    std::string index;       // the 2005 data stores the index as a StringParam (e.g. objectName: "species", "human")
    bool operator==(const TemplateStringId &o) const { return table == o.table && index == o.index; }
};

struct StringIdParamData
{
    StringParam table;
    StringParam index;
private:
    StringIdParamData(const StringIdParamData &);
    StringIdParamData &operator=(const StringIdParamData &);
public:
    StringIdParamData() {}
};

class StringIdParam : public TemplateBase<StringIdParamData, const StringIdParamData &>
{
public:
    StringIdParam();
    virtual ~StringIdParam();
    virtual void loadFromIff(Iff &file);
    TemplateStringId getStringIdValue() const;
protected:
    virtual void cleanSingleParam();
    virtual TemplateBase<StringIdParamData, const StringIdParamData &> *createNewParam();
};

struct TriggerVolumeParamData
{
    StringParam name;
    FloatParam radius;
    TriggerVolumeParamData() {}
private:
    TriggerVolumeParamData(const TriggerVolumeParamData &);
    TriggerVolumeParamData &operator=(const TriggerVolumeParamData &);
};

struct TriggerVolumeData
{
    std::string name;
    float radius;
    TriggerVolumeData() : radius(0.0f) {}
};

class TriggerVolumeParam : public TemplateBase<TriggerVolumeParamData, const TriggerVolumeParamData &>
{
public:
    TriggerVolumeParam();
    virtual ~TriggerVolumeParam();
    virtual void loadFromIff(Iff &file);
    TriggerVolumeData getTriggerVolumeValue() const;
protected:
    virtual void cleanSingleParam();
    virtual TemplateBase<TriggerVolumeParamData, const TriggerVolumeParamData &> *createNewParam();
};

class DynamicVariableParamData
{
public:
    enum DataType { UNKNOWN, INTEGER, FLOAT, STRING, LIST };
    DynamicVariableParamData();
    virtual ~DynamicVariableParamData();
    void loadFromIff(Iff &file);
    void clean();

    std::string m_name;
    DataType m_type;
    IntegerParam *m_iparam;
    FloatParam *m_fparam;
    StringParam *m_sparam;
    std::vector<DynamicVariableParamData *> *m_lparam;
private:
    DynamicVariableParamData(const DynamicVariableParamData &);
    DynamicVariableParamData &operator=(const DynamicVariableParamData &);
};

class DynamicVariableParam : public TemplateBase<DynamicVariableParamData, const DynamicVariableParamData &>
{
public:
    DynamicVariableParam();
    virtual ~DynamicVariableParam();
    virtual void loadFromIff(Iff &file);
    bool isExtendingBaseList() const { return m_extendBaseList; }
protected:
    virtual void cleanSingleParam();
    virtual TemplateBase<DynamicVariableParamData, const DynamicVariableParamData &> *createNewParam();
private:
    bool m_extendBaseList;
};

template <class V> void VectorParamData::adjustVector(V &pos) const
{
    pos.x += x.getValue();
    if (!ignoreY) pos.y += y.getValue();
    pos.z += z.getValue();
    // radius randomisation needs Random::randomReal -> UNIMPLEMENTED for radius > 0
    if (radius.isLoaded() && radius.getType() != FloatParam::NONE && radius.getValue() > 0.0f)
        ObjectTemplateSupport::reportUnimplemented("VectorParamData::adjustVector radius randomisation");
}

#endif
