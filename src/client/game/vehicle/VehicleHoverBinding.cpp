// VehicleHoverBinding.cpp -- see VehicleHoverBinding.h.
#include "VehicleHoverBinding.h"

#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Object.h"
#include "RangedIntCustomizationVariable.h"
#include "SaddleExternals.h"
#include "TangibleNameDecoration.h"
#include "VehicleHoverDynamics.h"
#include "VehicleHoverDynamicsClient.h"
#include "VehicleHoverProbes.h"

namespace
{
    // the CustomizationData of the object's CustomizationDataProperty with an added reference
    CustomizationData *fetchCustomizationData(Object *object)
    {
        if (!object)
            return 0;
        Property *const property = object->getProperty(CustomizationDataProperty::getClassPropertyId());
        return property ? static_cast<CustomizationDataProperty *>(property)->getCustomizationData() : 0;
    }

    // the callbacks of the shared class take (const CustomizationData *, void *) where the CustomizationData class takes (const CustomizationData &
    // const void *); both are cdecl and pass a reference as a pointer, which is exactly how the original registers its thunk
    void addModifiedCallback(CustomizationData *data, VehicleHoverDynamics::CustomizationModifiedCallback callback, void *context)
    {
        data->registerModificationListener(reinterpret_cast<CustomizationData::ModificationCallback>(callback), context);
    }
    void removeModifiedCallback(CustomizationData *data, VehicleHoverDynamics::CustomizationModifiedCallback callback, void *context)
    {
        data->deregisterModificationListener(reinterpret_cast<CustomizationData::ModificationCallback>(callback), context);
    }
    void releaseCustomizationData(CustomizationData *data) { data->release(); }

    // the RangedIntCustomizationVariable dynamic cast
    bool getRangedIntValue(CustomizationData *data, const char *variableName, int &value)
    {
        RangedIntCustomizationVariable *const variable = dynamic_cast<RangedIntCustomizationVariable *>(data->findVariable(variableName));
        if (!variable)
            return false;
        value = variable->getValue();             // vtable +0x1c
        return true;
    }
    bool setRangedIntValue(CustomizationData *data, const char *variableName, int value)
    {
        RangedIntCustomizationVariable *const variable = dynamic_cast<RangedIntCustomizationVariable *>(data->findVariable(variableName));
        if (!variable)
            return false;
        variable->setValue(value);                // vtable +0x20
        return true;
    }

    // operator new(0x159c)
    Dynamics *createVehicleHoverDynamicsClient(Object &owner, float yaw, float hoverHeight, const char *clientDataFilename)
    {
        return new VehicleHoverDynamicsClient(&owner, yaw, hoverHeight, clientDataFilename);
    }
}

void VehicleHoverBinding::install()
{
    VehicleHoverDynamics::Externals &externals = VehicleHoverDynamics::externals();
    externals.findMinimumHoverPlane = &VehicleHoverProbes::findMinimumHoverPlane;
    externals.findMinimumHoverHeight = &VehicleHoverProbes::findMinimumHoverHeight;
    externals.fetchCustomizationData = &fetchCustomizationData;
    externals.addModifiedCallback = &addModifiedCallback;
    externals.removeModifiedCallback = &removeModifiedCallback;
    externals.releaseCustomizationData = &releaseCustomizationData;
    externals.getRangedIntValue = &getRangedIntValue;
    externals.setRangedIntValue = &setRangedIntValue;
    SaddleExternals::hooks().createVehicleHoverDynamicsClient = &createVehicleHoverDynamicsClient;
    TangibleNameDecoration::install();                                                                // the vehicle destroyed / disabled and corpse names
}
