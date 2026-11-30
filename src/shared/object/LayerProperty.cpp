// LayerProperty.cpp -- see LayerProperty.h.
#include "LayerProperty.h"

PropertyId LayerProperty::getClassPropertyId() { return PropertyIds::layerProperty; }

LayerProperty::LayerProperty(Object &owner) : Property(getClassPropertyId(), owner), m_layer(nullptr) {}

LayerProperty::~LayerProperty()
{
    if (m_layer)
    {
        delete m_layer;     // (**(code **)**layer)(1): the deleting destructor of the layer
        m_layer = nullptr;
    }
}

void LayerProperty::setLayer(TerrainLayerBase *layer)
{
    if (m_layer)
        delete m_layer;
    m_layer = layer;
}
