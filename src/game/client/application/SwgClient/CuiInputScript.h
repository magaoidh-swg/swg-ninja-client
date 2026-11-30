// no original counterpart
// CuiInputScript.h -- the scripted keyboard of `SwgClient_r.exe --cui --world-replay <capture> --screenshot <png> --input-script`.
//
// After the replay's shots the script types into the real chain (IoWinManager -> CuiIoWin -> UIManager -> the chat window / GroundScene -> the input map ->
// PlayerCreatureController) exactly what a user does in the world and records what happened in <png without extension>.input.txt:
//   typing     the letters w a s d typed with no widget focused (the default "swg" scheme binds no letter, so they open the chat input and are typed into it)
//   arrow      the Up arrow held while the chat input holds the focus (the text box owns the arrow keys), then Enter sends the line and gives the focus back
//   walk       the Up arrow held again: the player moves, DataTransform messages go out
//   startChat  Enter with nothing focused opens the chat input (CMD_uiStartChat's route "startChat"), a text is typed and Enter sends it as spatial chat
// Messages the client sends are counted through the ControllerWireBridge sink (the replay has no connection).
// A walk holds its key until the client shows the walk and a pause before a walk waits until the player is at rest (each wait is recorded as a "wait." line), so
// the distances walked do not follow the frame rate; SWG_INPUT_SCRIPT_TRACE=1 adds one "trace" line a frame to the report.
#ifndef SWG_SWGCLIENT_CUIINPUTSCRIPT_H
#define SWG_SWGCLIENT_CUIINPUTSCRIPT_H

#include <string>

class GroundScene;

namespace CuiInputScript
{
    void setReportPath(const std::string &path);
    // WorldReplayOptions::scriptedInput
    bool frame(int frame, GroundScene &scene);
}

#endif
