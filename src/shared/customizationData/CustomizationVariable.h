// CustomizationVariable.h -- abstract base of the named, persistable values stored in a CustomizationData.
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONVARIABLE_H
#define SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONVARIABLE_H

#include <cstdint>
#include <string>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CustomizationData;
class ObjectTemplateCustomizationDataWriter;   // tool-side exporter; the client never implements it (slot 5 is empty in every client subclass)

class CustomizationVariable
{
    friend class CustomizationData;

public:
    typedef std::vector<uint8_t> ByteVector;

    virtual ~CustomizationVariable();
    virtual bool doesVariablePersist() const = 0;                                              // slot 1
    virtual int  getPersistedDataByteCount() const = 0;                                        // slot 2
    virtual void saveToByteVector(ByteVector &data) const = 0;                                 // slot 3
    virtual bool restoreFromByteVector(ByteVector const &data, int startIndex, int length) = 0;// slot 4
    virtual void writeObjectTemplateExportString(const std::string &variablePathName, ObjectTemplateCustomizationDataWriter &writer) const = 0;   // slot 5
    virtual void alter(CustomizationData &owner);

    const CustomizationData *getOwner() const { return m_owner; }
    CustomizationData *getOwner() { return m_owner; }

protected:
    CustomizationVariable();
    void signalVariableModified() const;

private:
    CustomizationVariable(const CustomizationVariable &);
    CustomizationVariable &operator=(const CustomizationVariable &);
    void setOwner(CustomizationData *owner) { m_owner = owner; }

    CustomizationData *m_owner;   // +4
};

SWG_ORIGINAL_LAYOUT(sizeof(CustomizationVariable) == 8, "CustomizationVariable is 8 bytes (vptr, owner)");

#endif
