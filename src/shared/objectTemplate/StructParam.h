// StructParam.h -- StructParam<ObjectTemplate>: a template parameter whose value is a nested ObjectTemplate "struct".
//
// Original class:
//   StructParam<ObjectTemplate>, element size 0x14:
//     +0 vptr, +4 ObjectTemplate* single, +8 dataType, +0xc weighted list*, +0x10 loaded.
//     Members: loadFromIff, saveToIff, the destructor (cleanData), cleanSingleParam (delete single), createNewParam.
//   loadFromIff: int8 dataType; 0 -> cleanData; 1 (SINGLE) -> int32 struct tag, exitChunk, create the struct through
//     the ObjectTemplate binding map with an empty filename, loadFromIff(file) (the struct's own FORM),
//     then enterChunk() to re-enter the chunk that follows the FORM ("XXXX" in saved files; the save routine
//     writes type, tag, exitChunk, the struct FORM, then insertChunk('XXXX'));
//     2 (WEIGHTED_LIST) -> int32 count, per entry int32 weight + nested StructParam.
//   File layout of a list element therefore is:  [type=1][tag] FORM <tag> {...} XXXX[...next element or nothing...]
//   Robustness difference: an unknown struct tag (the original dereferences a null template) is recorded as a load
//   problem and the unreadable FORM is skipped.
#ifndef SWG_SHARED_STRUCTPARAM_H
#define SWG_SHARED_STRUCTPARAM_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "TemplateParameter.h"

template <class SP>
class StructParam : public TemplateBase<SP *, SP *>
{
    typedef TemplateBase<SP *, SP *> Base;
public:
    StructParam() { this->m_dataSingle = 0; }                   // region (ctor inlined at the allocation sites)
    virtual ~StructParam()
    {
        if (this->m_dataType == Base::SINGLE)
        {
            delete this->m_dataSingle;
            this->m_dataSingle = 0;
            this->m_dataType = Base::NONE;
        }
    }
    bool isInitialized() const { return this->m_dataType != Base::NONE; }

    virtual void loadFromIff(Iff &file)
    {
        const int dataType = file.read_int8();
        if (dataType == Base::NONE)
        {
            this->cleanData();
        }
        else if (dataType == Base::SINGLE)
        {
            const Tag tag = file.read_uint32();
            file.exitChunk();
            ObjectTemplateList::CreateDataResourceFunc create = DataResourceList<ObjectTemplate>::findBinding(tag);
            SP *created = 0;
            if (create)
            {
                created = static_cast<SP *>(create(std::string()));
                if (created) created->loadFromIff(file);
            }
            else
            {
                ObjectTemplateSupport::reportLoadProblem("StructParam: no binding for struct tag " + tagToString(tag));
                if (file.isCurrentForm())
                {
                    file.enterForm();
                    file.exitForm();
                }
            }
            file.enterChunk();
            this->cleanData();
            this->m_dataSingle = created;
            this->m_dataType = Base::SINGLE;
            this->m_loaded = true;
        }
        else if (dataType == Base::WEIGHTED_LIST)
        {
            this->setValue(new typename Base::WeightedList);
            this->loadWeightedListFromIff(file);
        }
        else
        {
            Base::unknownType("struct", dataType);
        }
    }

protected:
    virtual void cleanSingleParam()
    {
        delete this->m_dataSingle;
        this->m_dataSingle = 0;
    }
    virtual Base *createNewParam() { return new StructParam; }   // region
};

typedef StructParam<ObjectTemplate> StructParamOT;

#endif
