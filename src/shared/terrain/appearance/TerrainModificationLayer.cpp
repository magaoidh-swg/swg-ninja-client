// TerrainModificationLayer.cpp -- see TerrainModificationLayer.h.
#include "TerrainModificationLayer.h"

TerrainModificationLayer *TerrainModificationLayer::import(const std::vector<uint8_t> &fileImage, std::string *error)
{
    swg::terrain::ParseReport report;
    std::unique_ptr<swg::terrain::Layer> layer = swg::terrain::Terrain::importLayer(fileImage, report);
    if (!layer)
    {
        if (error)
            *error = report.errors.empty() ? std::string("not a terrain layer") : report.errors.front();
        return nullptr;
    }
    return new TerrainModificationLayer(std::move(layer));
}
