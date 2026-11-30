// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

// SharedObjectTemplate::postLoad, then, when the structure footprint file name is not empty, the 0x28 byte StructureFootprint (+0x404).
// the footprint is created on first use per file name by StructureFootprints::get (src/client/game/structure/ClientLotManagerNotification.cpp); see the
// SharedTangibleObjectTemplate.cpp copy of this function.
void SharedTangibleObjectTemplate::postLoad()
{
    SharedObjectTemplate::postLoad();
}

// vtable slot 17; the name is inferred from the body, there is no symbol
void SharedTangibleObjectTemplate::createCustomizationData(Object *) const
{
    ObjectTemplateSupport::reportUnimplemented("SharedTangibleObjectTemplate::createCustomizationData: needs Object and CustomizationData");
}
