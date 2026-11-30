// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

// SharedTangibleObjectTemplate::postLoad, then m_movementTable = new MovementTable
// movementDatatable filename).  UNIMPLEMENTED: the DataTable based MovementTable is not part of this package.
void SharedCreatureObjectTemplate::postLoad()
{
    SharedTangibleObjectTemplate::postLoad();
    if (m_movementDatatable.isLoaded())
        ObjectTemplateSupport::reportUnimplemented("SharedCreatureObjectTemplate::postLoad: MovementTable construction from movementDatatable");
}

void SharedCreatureObjectTemplate::createCustomizationData(Object *) const
{
    ObjectTemplateSupport::reportUnimplemented("SharedCreatureObjectTemplate::createCustomizationData: needs Object and CustomizationData");
}
