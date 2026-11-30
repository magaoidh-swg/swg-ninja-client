// CuiWidgetGroundRadarTerrainBinding.h -- binds CuiWidgetGroundRadarHost::Services::generateRadarMap to the real ClientProceduralTerrainAppearance::generateRadarMap
// Own library (swg_client_cui_widget_ground_radar_terrain) because swg_client_terrain_appearance carries the real TerrainObject classes and
// may not be linked into a binary that also links the src/client/game/core stand-in.  Call install() at startup once the real terrain library is linked.
#ifndef SWG_CLIENT_CUIWIDGETS_GROUNDRADAR_CUIWIDGETGROUNDRADARTERRAINBINDING_H
#define SWG_CLIENT_CUIWIDGETS_GROUNDRADAR_CUIWIDGETGROUNDRADARTERRAINBINDING_H

namespace CuiWidgetGroundRadarTerrainBinding
{
    void install();
}

#endif
