// CuiFadeProbe.h -- test support of the client (not a function of the original): the fade-in of the character selection's preview creature, frame by frame.
//
// With SWG_FADE_PROBE=<file> every frame drawn while the character selection (AvatarSelection) is the current screen appends one line to <file>, from the frame the page
// is first drawn until 10 frames after the preview creature's fade-in ended (or 60 s):
//   frame=<n>;t=<ms since the first line>;dt=<Clock::frameTime, float bits>;dts=<the same, decimal>;ui=<UIClock time, 1/60 s ticks>;limit=<Clock frame rate limit>;
//   state=<SkeletalAppearance2 fade state: 0 uninitialized, 1 waiting for the load, 2 fading in, 3 not fading>;fade=<fade amount, float bits>;fades=<decimal>
//   (state=-1: no creature in the viewer yet)
// The first line is a header: probe=<probe id>;freq=<QPC frequency>;limit=<frame rate limit>.  The sample is taken after the frame's draw: the UI clock and the viewer's
// alter (CuiWidget3dObjectListViewer::Notify, from UIManager::Update) and the first render (SkeletalAppearance2::render starts the fade)
// of the frame are in it.  A frame whose ui differs from the previous line's is a frame in which the UI clock notified its listeners, the viewer among them.
// The server script of --cui-selftest-server presses Next only once finished() says so.
#ifndef SWG_SWGCLIENT_CUIFADEPROBE_H
#define SWG_SWGCLIENT_CUIFADEPROBE_H

class CuiWidget3dObjectListViewer;

namespace CuiFadeProbe
{
    bool enabled();
    void reset();
    // after the frame's draw: `avatarPageCurrent` = the character selection is the current screen, `viewer` its CuiWidget3dObjectListViewer
    void afterDraw(bool avatarPageCurrent, CuiWidget3dObjectListViewer *viewer);
    // true when the probe is off, or it has written its last line
    bool finished();
}

#endif
