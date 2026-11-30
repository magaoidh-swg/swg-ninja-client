// CuiWidgetGroundRadarTerrainBinding.cpp -- see CuiWidgetGroundRadarTerrainBinding.h.
#include "CuiWidgetGroundRadarTerrainBinding.h"

#include "ClientProceduralTerrainAppearance.h"
#include "CuiWidgetGroundRadarHost.h"
#include "Vector.h"

void CuiWidgetGroundRadarTerrainBinding::install()
{
    CuiWidgetGroundRadarHost::services().generateRadarMap = [](ClientProceduralTerrainAppearance &appearance, const Vector &center, float radius, int size,
                                                               CuiWidgetGroundRadarHost::RadarMapResult &result, bool radar, const float color[4], bool drawCells) {
        ClientProceduralTerrainAppearance::RadarMapResult mapResult;
        mapResult.shader = nullptr;
        mapResult.x = mapResult.y = mapResult.z = 0.0f;
        appearance.generateRadarMap(center, radius, size, mapResult, radar, color, drawCells);
        result.shader = mapResult.shader;
        result.x = mapResult.x;
        result.y = mapResult.y;
        result.z = mapResult.z;
    };
}
