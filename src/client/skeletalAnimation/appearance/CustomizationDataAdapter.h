// CustomizationDataAdapter.h -- RECONSTRUCTION GLUE: implements the CustomizationDataAccess seam of the skeletal mesh generators (src/client/skeletalAnimation/mesh) on top of the
// real CustomizationData (src/shared/customizationData).  The original generators call CustomizationData directly; the mesh library reaches it only through the interface.
//   findRangedIntVariable  -> CustomizationData::findConstVariable cast to RangedIntCustomizationVariable, getValue
//   addRangedIntVariable  -> CustomizationData::addVariableTakeOwnership of a new BasicRangedIntCustomizationVariable(value, minimum, maximumExclusive)
//   register / deregisterModificationListener -> CustomizationData::register / deregisterModificationListener through a trampoline that hands the
//                            listener the adapter instead of the CustomizationData
//   fetch / release  -> CustomizationData::fetch / release
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_CUSTOMIZATIONDATAADAPTER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_CUSTOMIZATIONDATAADAPTER_H

#include "MeshGeneratorInterfaces.h"

#include <vector>

class CustomizationData;

class CustomizationDataAdapter : public CustomizationDataAccess
{
public:
    explicit CustomizationDataAdapter(CustomizationData &customizationData);
    virtual ~CustomizationDataAdapter();

    CustomizationData &getCustomizationData() const { return *m_customizationData; }

    virtual bool findRangedIntVariable(const std::string &variablePathName, int *value) const;
    virtual void addRangedIntVariable(const std::string &variablePathName, int value, int minimumValue, int maximumValueExclusive);
    virtual bool hasVariable(const std::string &variablePathName) const;
    virtual void registerModificationListener(ModificationListener listener, const void *context);
    virtual void deregisterModificationListener(ModificationListener listener, const void *context);
    virtual void fetch();
    virtual void release();

private:
    struct Registration
    {
        CustomizationDataAdapter *m_adapter;
        ModificationListener      m_listener;
        const void               *m_context;
    };
    static void trampoline(const CustomizationData &customizationData, const void *context);

    CustomizationData          *m_customizationData;
    std::vector<Registration *> m_registrations;
};

#endif
