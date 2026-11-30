// TerrainModificationLayer.h -- a terrain modification layer as an object can own it: the parsed layer tree of a .lay file (swg::terrain::Layer) behind the virtual destructor
// LayerProperty deletes it through.  The terrain generator adds the layer to its layer array (ProceduralTerrainAppearance::addLayer -> TerrainGenerator::addLayer)
// and reads its boundaries, filters and affectors while it builds chunks; ClientObjectTerrainModificationNotification moves the layer to its object with
// TerrainModificationHelper.
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_TERRAINMODIFICATIONLAYER_H
#define SWG_SHARED_TERRAIN_APPEARANCE_TERRAINMODIFICATIONLAYER_H

#include "LayerProperty.h"
#include "Terrain.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class TerrainModificationLayer : public TerrainLayerBase
{
public:
    explicit TerrainModificationLayer(std::unique_ptr<swg::terrain::Layer> layer) : m_layer(std::move(layer)) {}

    swg::terrain::Layer &getLayer() { return *m_layer; }
    const swg::terrain::Layer &getLayer() const { return *m_layer; }

    // TerrainModificationHelper::importLayer on the bytes of a .lay file; null (with `error` set) when the file is not a layer
    static TerrainModificationLayer *import(const std::vector<uint8_t> &fileImage, std::string *error = nullptr);

private:
    TerrainModificationLayer(const TerrainModificationLayer &);
    TerrainModificationLayer &operator=(const TerrainModificationLayer &);

    std::unique_ptr<swg::terrain::Layer> m_layer;
};

#endif
