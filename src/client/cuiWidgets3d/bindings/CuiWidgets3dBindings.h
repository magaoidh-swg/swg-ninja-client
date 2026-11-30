// CuiWidgets3dBindings.h -- binds the seams the SwgCui screens keep for the CUI 3D object widgets to the real widgets.
//
// The screens find their 3D viewers with dynamic_cast on the widgets of their pages (the original: __RTDynamicCast to CuiWidget3dObjectListViewer /
// CuiWidget3dPaperdoll) and call them through small interfaces that their libraries own:
//   CuiIconViewer, CuiDragObjectSource (cuiGame/icons)  InventoryObjectViewer (inventory)  ExamineHost::ObjectViewer / ExamineHost::Paperdoll (examine)
//   SwgCuiSplitterViewer (trade)  CraftObjectViewer (crafting)  CraftResultHost::ObjectListViewer (craftingResult)  CuiMissionViewer (mission)
// The widget library (swg_client_cui_widgets3d) cannot depend on those screen libraries, so this library derives one class per widget that implements every
// interface on top of the real widget (each method forwards to the original function named next to it) and registers THAT class under the widget's loader tag
// (UILoaderSetup), so every page the CuiManager loader builds holds widgets the screens' dynamic_casts find.  install also binds:
//   * CuiIconHost::createObjectListViewer (new CuiWidget3dObjectListViewer): a CuiIconHost whose other services keep their defaults,
//   * SwgCuiProviderHost::getInventoryState / setInventoryState (CuiInventoryState::loadState / saveState) the same way,
//   * SwgCuiCoreHost::services.resetInventoryState (CuiInventoryState, called by SwgCuiManager on the scene change),
//   * CuiInventoryState::host (Game::getPlayerPath / Game::getPlayer) when the game core library is linked.
// The executable calls install() once, before CuiManager::install builds its loader (CuiRuntime::install).  Not bound here: the character select viewer hooks of
// SwgCuiLoginHost (the preview creature is not built yet), the toolbar's setFitDistanceFactor (keeps it outside CuiIconViewer).
#ifndef SWG_CLIENT_CUIWIDGETS3D_BINDINGS_CUIWIDGETS3DBINDINGS_H
#define SWG_CLIENT_CUIWIDGETS3D_BINDINGS_CUIWIDGETS3DBINDINGS_H

// the bound classes: CuiWidgets3dBoundWidgets.h
namespace CuiWidgets3dBindings
{
    // registers the bound widget classes under the loader tags, then the plain CuiGenericRenderer (CuiWidgets3dSetup::install), and installs the hosts above
    void install();
    bool isInstalled();
}

#endif
