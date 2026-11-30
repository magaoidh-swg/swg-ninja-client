// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

// SharedTangibleObjectTemplate::postLoad, then m_movementTable = new MovementTable
// movementDatatable filename).  UNIMPLEMENTED here: see the SharedCreatureObjectTemplate.cpp copy of this function, which constructs the MovementTable.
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
