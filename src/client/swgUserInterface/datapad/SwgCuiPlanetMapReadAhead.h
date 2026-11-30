// SwgCuiPlanetMapReadAhead.h -- the planet map's texture read ahead for its first draw ([ClientImprovements] smoothPlay).
//
//
// The first opening of the planet map (WS_PlanetMap, SwgCuiPlanetMap) draws the map image of the current planet, whose texture canvas loads its
// texture at that first draw (UIImage::Render -> CuiLayer::TextureCanvas::Load -> TextureList::fetch -> Texture -> TreeFile::open): the file
// (texture/ui_map_<planet>.dds) is read and inflated on the main thread, which takes most of that frame (about 80 ms).  The canvas gives
// its texture back 10 s after the map was closed (CuiManager::update), so a later opening reads the file again.
//
// With smoothPlay on (CuiLayer::TextureCanvas::IsReadAheadOn) the canvases of the current planet's map are marked for the held read-ahead
// (TextureCanvas::SetReadAhead) once the scene's loading screen goes down: a worker thread reads and inflates the file ahead, the first draw takes the bytes.
// The canvases of the previous planet are unmarked at the scene change (their held bytes go).  Nothing in the UI changes: no window is opened, created or
// laid out, the map is drawn from the same file at the same moment.  With smoothPlay off nothing is marked (IsReadAheadOn is false): the unimproved path.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAPREADAHEAD_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAPREADAHEAD_H

#include <string>
#include <vector>

class UIBaseObject;

namespace SwgCuiPlanetMapReadAhead
{
    // the listener of "CuiLoadingManager::FullscreenLoadingDisabled" and "Game::SCENE_CHANGED" (SwgCuiDatapadSetup::registerMediators installs it)
    void install();
    void remove();

    // the texture file names of the texture canvases the images under `root` draw from (UIImage::GetCanvas and its style's source canvas), in tree order,
    // each name once
    void collectTextureFiles(const UIBaseObject &root, std::vector<std::string> &files);
    // marks the texture canvases of the current planet's map (`sceneId`; a scene without a map of its own: none) for the held read-ahead and unmarks the ones
    // marked before; the number of canvases marked (0 when smoothPlay is off or the planet map page is not loaded)
    int markPlanet(const std::string &sceneId);
    void unmarkAll();
    const std::vector<std::string> &getMarkedFiles();   // the texture files of the canvases marked now
}

#endif
