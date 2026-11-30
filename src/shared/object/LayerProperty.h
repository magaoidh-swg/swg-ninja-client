// LayerProperty.h -- the property that attaches a terrain modification layer (TerrainGenerator::Layer) to an object: the flattening / road / lake rules of a structure or of a
// theater that the terrain generator runs at the object's position (ClientObject::setLayer / getLayer, ClientObjectTerrainModificationNotification).
//
#ifndef SWG_SHARED_OBJECT_LAYERPROPERTY_H
#define SWG_SHARED_OBJECT_LAYERPROPERTY_H

#include "Property.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// What LayerProperty owns: deleting it deletes the layer (the virtual destructor of TerrainGenerator::Layer, vtable slot 0)
class TerrainLayerBase
{
public:
    virtual ~TerrainLayerBase() {}
};

class LayerProperty : public Property
{
public:
    static PropertyId getClassPropertyId();

    explicit LayerProperty(Object &owner);
    virtual ~LayerProperty();

    void setLayer(TerrainLayerBase *layer);
    TerrainLayerBase *getLayer() const { return m_layer; }

private:
    LayerProperty();
    LayerProperty(const LayerProperty &);
    LayerProperty &operator=(const LayerProperty &);

    TerrainLayerBase *m_layer;   // +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(LayerProperty) == 0x10, "LayerProperty is 0x10 bytes (Property + the layer pointer at +0xc)");

#endif
