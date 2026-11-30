// test-isolation
// ScriptSettle.h -- when the scripted keyboard / mouse of a world replay (CuiInputScript, CuiTargetScript) may start.
//
// The scripts counted 30 frames from the end of the shots ("settle") and went on.  A frame is a few milliseconds on an idle machine and several hundred when a full test
// suite runs next to it, while what the first steps look at (the replayed creatures' appearances, the HUD's textures, the object stream) is loaded by the asynchronous
// loader's thread and by the cached file manager in wall clock time: a script that started before the loader was idle found nothing to target or to project.  The scene
// itself is already declared ready by the loader's idle state (WorldReplay's ready test, the original's), so the scripts wait for the same condition after their
// frames, for at most kMaxWaitMilliseconds, and the steps and checks stay what they were.
#ifndef SWG_SWGCLIENT_SCRIPTSETTLE_H
#define SWG_SWGCLIENT_SCRIPTSETTLE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "AsynchronousLoader.h"

namespace ScriptSettle
{
    const ULONGLONG kMaxWaitMilliseconds = 30000;

    class Gate
    {
    public:
        // called once per frame while the script is at its "settle" step: true when the step may end
        bool mayLeave()
        {
            if (m_started == 0)
                m_started = GetTickCount64();
            if (AsynchronousLoader::isIdle())
                return true;
            return GetTickCount64() - m_started > kMaxWaitMilliseconds;
        }
        void reset() { m_started = 0; }

    private:
        ULONGLONG m_started = 0;
    };
}

#endif
