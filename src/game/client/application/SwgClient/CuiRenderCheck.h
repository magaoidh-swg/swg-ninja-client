// CuiRenderCheck.h -- the screen shots of the login / character select render check (SwgClient_r.exe --cui-selftest-server with SWG_SMOKE_SHOTS=<directory>).
//
// The render faults it looks for: the login screen black instead of its backdrop, the character select page smearing its old frames (nothing covers the frame
// when the backdrop page is not up), a thin dark line from the top-left to the bottom-right corner, a black face and hair on the preview creature.  This module is the
// in-process half of the check (the shots and the text file it writes are examined afterwards).  Test support of the client, not a reconstruction of a function of the original.
//
//   loginStep()  once per frame while the login page is up, before the dummy account is typed:
//     w25_login        the login page once it has been up for 2.5 s (the backdrop textures are loaded asynchronously)
//   step()       once per frame once the avatar page shows the preview creature, before Next is pressed:
//     w25_backdrop_a   every widget child of the root page but the backdrop's /Back hidden for one frame: what the backdrop alone draws over the frame
//     w25_page         the avatar page with its 3D viewer hidden for one frame: the page without the creature
//     w25_avatar_a     the avatar page, the viewer camera at the page's yaw (the camera sees the creature's face)
//     w25_avatar_b     the camera turned by a quarter turn
//     w25_avatar_c     the camera turned by half a turn
//     w25_backdrop_b   the backdrop alone again, after the camera turns
// A shot is asked for by the step before the frame is drawn and written by afterDraw() (Graphics::screenShot of the back buffer before the present); the camera is turned in
// the step after the shot was written and the next shot waits until the viewer has settled (3 frames and 2.5 s).  w25_render.txt in the same directory gets one line per shot
// with the screen size, the cached fill mode (Graphics::getFillMode after the previous frame's UI pass: 1 = solid), and for the avatar shots the viewer's render
// rectangle, where the head joint and the face of the preview creature project and whether the camera is in front of the face.
// The pointer (and with it the tooltip) is not drawn while the check runs (UIManager::SetDrawCursor false), so that it does not cover what is measured.
#ifndef SWG_CLIENT_APPLICATION_CUIRENDERCHECK_H
#define SWG_CLIENT_APPLICATION_CUIRENDERCHECK_H

#include <string>

class CuiWidget3dObjectListViewer;

namespace CuiRenderCheck
{
    // the directory SWG_SMOKE_SHOTS names (empty: the check does not run)
    const std::string &directory();
    void reset();
    // one step per frame while the login page is up, before IoWinManager::draw; true when the login shot was taken (also when the check does not run)
    bool loginStep();
    // one step per frame on the avatar page, before IoWinManager::draw; true when every shot was taken (also when the check does not run)
    bool step(CuiWidget3dObjectListViewer *viewer);
    // after IoWinManager::draw / Graphics::endScene, before the present
    void afterDraw();
}

#endif
