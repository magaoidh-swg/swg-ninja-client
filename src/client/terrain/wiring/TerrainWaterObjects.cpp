// see TerrainWaterObjects.h
#include "TerrainWaterObjects.h"

#include "ClientGlobalWaterManager2.h"
#include "ClientLocalWaterManager.h"
#include "FileName.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "Rectangle2d.h"
#include "Terrain.h"
#include "TerrainAppearance.h"
#include "TerrainRiverWater.h"
#include "Vector.h"
#include "Vector2d.h"
#include "WaterManager.h"

#include <cmath>

using swg::terrain::Affector;
using swg::terrain::Boundary;
using swg::terrain::Layer;

namespace
{
    struct Context
    {
        const TerrainAppearance &appearance;
        const ProceduralTerrainAppearanceTemplate &appearanceTemplate;
        ClientLocalWaterManager &local;
        std::vector<WaterManager *> &waterList;
        TerrainWaterObjects::Result result;
    };

    void scanLayer(Context &context, const Layer &layer)
    {
        // the boundaries
        for (size_t i = 0; i < layer.boundaries.size(); ++i)
        {
            const Boundary &boundary = layer.boundaries[i];
            if (!boundary.hdr.active)
                continue;
            if (boundary.kind == Boundary::Polygon && boundary.localWaterTable)             // type 2, byte +0x38
            {
                std::vector<Vector2d> points;
                for (size_t p = 0; p < boundary.points.size(); ++p)
                    points.push_back(Vector2d(boundary.points[p].x, boundary.points[p].z));
                const FileName shader(FileName::P_shader, boundary.waterShader.c_str(), nullptr);
                context.local.addWater(boundary.hdr.name.c_str(), shader.getString(), boundary.waterShaderSize, points, boundary.waterHeight, Vector2d(0.0f, 0.0f), 0.0f);
                ++context.result.polygons;
            }
            if (boundary.kind == Boundary::Rectangle && boundary.localWaterTable)           // type 1, byte +0x58
            {
                const swg::terrain::Rect2 &rect = boundary.rect;                           // +0x1c .. +0x28
                if (boundary.localGlobalWaterTable)                                         // byte +0x59: a global water manager clipped to the rectangle
                {
                    const FileName shader(FileName::P_shader, boundary.waterShader.c_str(), nullptr);
                    const Rectangle2d clip(rect.x0, rect.z0, rect.x1, rect.z1);
                    WaterManager *const manager = new ClientGlobalWaterManager2(context.appearance, context.appearanceTemplate.getMapWidthInMeters(), shader.getString(),
                                                                                 boundary.waterShaderSize, boundary.waterHeight, &clip);
                    context.waterList.push_back(manager);
                    ++context.result.globalRectangles;
                }
                else
                {
                    std::vector<Vector2d> points;
                    points.push_back(Vector2d(rect.x0, rect.z0));
                    points.push_back(Vector2d(rect.x1, rect.z0));
                    points.push_back(Vector2d(rect.x1, rect.z1));
                    points.push_back(Vector2d(rect.x0, rect.z1));
                    const FileName shader(FileName::P_shader, boundary.waterShader.c_str(), nullptr);
                    context.local.addWater(boundary.hdr.name.c_str(), shader.getString(), boundary.waterShaderSize, points, boundary.waterHeight, Vector2d(0.0f, 0.0f), 0.0f);
                    ++context.result.rectangles;
                }
            }
        }

        // the rivers
        for (size_t i = 0; i < layer.affectors.size(); ++i)
        {
            const Affector &affector = layer.affectors[i];
            if (!affector.hdr.active || affector.kind != Affector::River || !affector.hasLocalWaterTable)    // type 0xf, byte +0x25f8
                continue;
            ++context.result.rivers;
            std::vector<TerrainRiverWater::Segment> segments;
            TerrainRiverWater::createSegments(affector, segments);
            for (size_t s = 0; s < segments.size(); ++s)
            {
                const TerrainRiverWater::Segment &segment = segments[s];
                std::vector<Vector> vertices(segment.corner, segment.corner + 4);
                if (affector.waterShader.empty())                                           // the shader name pointer (+0x2608)
                    continue;
                float x = segment.flowX;
                float z = segment.flowZ;
                const float length = std::sqrt(x * x + z * z);
                if (1e-05f <= length)
                {
                    const float inverse = 1.0f / length;
                    x *= inverse;
                    z *= inverse;
                }
                const FileName shader(FileName::P_shader, affector.waterShader.c_str(), nullptr);
                context.local.addWater(affector.hdr.name.c_str(), shader.getString(), affector.waterShaderSize, vertices, Vector2d(x, -z), affector.velocity);
                ++context.result.riverQuads;
            }
        }

        // the child layers
        for (size_t i = 0; i < layer.children.size(); ++i)
            if (layer.children[i]->hdr.active)
                scanLayer(context, *layer.children[i]);
    }
}

TerrainWaterObjects::Result TerrainWaterObjects::create(const TerrainAppearance &appearance, const ProceduralTerrainAppearanceTemplate &appearanceTemplate,
                                                        ClientLocalWaterManager &local, std::vector<WaterManager *> &waterList)
{
    Context context = { appearance, appearanceTemplate, local, waterList, TerrainWaterObjects::Result() };
    const std::vector<std::unique_ptr<Layer> > &layers = appearanceTemplate.getTerrain().layers();
    for (size_t i = 0; i < layers.size(); ++i)
        if (layers[i]->hdr.active)
            scanLayer(context, *layers[i]);
    return context.result;
}
