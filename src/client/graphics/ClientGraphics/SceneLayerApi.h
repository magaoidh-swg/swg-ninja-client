// the marker between the 3D scene and the UI of a frame, for the visual upgrades of the Direct3D 9 plugin ([ClientImprovements] renderScale and msaa
// draw the scene into a target of their own; the UI stays at the window's resolution).
// SceneLayerApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin exports one more function, Recon_SceneLayer, which the original
// s207_r.dll does not have.  The game calls it through Graphics::sceneLayer (looked up once per installed plugin; a plugin without the export is not
// called).  CuiIoWin::draw sends E_uiBegins right after the scene below the UI is drawn -- after Bloom::postSceneRender, before the ground scene's
// overlays and CuiManager::render.  The plugin answers 1 when it composited a scene target there, else 0 and nothing happens (every key at its default).
#ifndef SWG_CLIENT_GRAPHICS_SCENELAYERAPI_H
#define SWG_CLIENT_GRAPHICS_SCENELAYERAPI_H

namespace SceneLayerApi
{
    enum Event
    {
        E_uiBegins = 1,     // the 3D scene of the frame is drawn; what follows (overlays, the UI) is drawn at the window's resolution
        E_frameBegins = 2   // reserved, not sent (the plugin's frame starts at beginScene)
    };
    typedef int (__cdecl *SceneLayerFunction)(int event);
}

#define SWG_SCENE_LAYER_EXPORT "Recon_SceneLayer"

#endif
