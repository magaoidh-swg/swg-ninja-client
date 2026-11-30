// Direct3d9GpuTiming.h -- GPU timestamps of the frame and of the visual upgrades' passes (improvement, measurement only, no counterpart in the original).
//
// Written from the Direct3D 9 documentation of queries (D3DQUERYTYPE_TIMESTAMP, _TIMESTAMPDISJOINT, _TIMESTAMPFREQ).  The same
// code runs on the system's Direct3D 9 and on DXVK.  No code from any other project.
//
// Off unless the test switch SWG_DV_GPU_TIMING=1 is set (Direct3d9TestSwitches.h: never with [ClientImprovements] enabled=0).  Off, every hook below is one
// test of a bool and no query is ever made: the plugin's Direct3D 9 calls are those without this file.  On:
//   * at every device creation and after every Reset the device is asked whether it has the three query types (CreateQuery(type, NULL)); a refusal (or a
//     query object it does not hand back) gives one log line, and nothing is queried again until the next install;
//   * a frame is bracketed from its first BeginScene to its Present: a TIMESTAMPDISJOINT pair around it, one TIMESTAMPFREQ, a timestamp at each end, and a
//     timestamp pair around every run of a timed part (the scene target's composite, the soft shadows' passes of a quad, the post pass, the HDR output's
//     convert pass -- which runs before the Present, so the frame's bracket closes after it), after whose end
//     stamp the commands so far are sent to the GPU (GetData(NULL, 0, D3DGETDATA_FLUSH): no wait) -- measured on the system's Direct3D 9 with NVIDIA's
//     driver: without it the end stamp stayed in the driver's command buffer until the Present and a part's time was the CPU's time to the end of the
//     frame.  A part's time is the GPU's from its first command to its last; the frame's is the GPU's elapsed time between the two ends of the frame,
//     waits for the CPU included (a CPU-bound frame reads as long as the CPU took);
//   * the frames form a ring of kFrames; a frame's results are read when its slot comes round again, without D3DGETDATA_FLUSH, so the measurement does not
//     stall the frame -- a frame whose results are not there by then is dropped (counted), a disjoint frame is discarded (counted);
//   * the queries are released before every Reset (the frames in flight are dropped) and made again after it;
//   * at removeDevice the frames still in flight are read (with the flush) and one line sums it up: mean, median and maximum ms per frame of every part.
// Recon_DvGetGpuTiming (DvTestApi.h) hands the same numbers to a test.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_GPUTIMING_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_GPUTIMING_H

#include "DvTestApi.h"

namespace Direct3d9
{
    namespace GpuTiming
    {
        enum Part { P_frame = RDV_frame, P_composite = RDV_composite, P_shadows = RDV_shadows, P_post = RDV_post, P_hdrConvert = RDV_hdrConvert,
                    P_count = RDV_count };

        extern bool on;                // SWG_DV_GPU_TIMING=1 at the last install (and enabled)
        void configure();              // installDevice, after readSceneSettings: reads the switch, forgets the last device's numbers
        void deviceCreated();          // the device was made, or Reset: the queries (asked for first)
        void deviceLost();             // before a Reset: the queries released, the frames in flight dropped
        void remove();                 // removeDevice: the frames in flight read, the summary line, the queries released
        void beginScene();             // api_beginScene: the first one of a frame opens the frame's bracket
        void beforePresent();          // api_present: closes it
        void begin(Part part);
        void end(Part part);
        int statistics(ReconDvGpuTiming *info, bool flush);

        class Scope
        {
        public:
            explicit Scope(Part part, bool when = true) : m_part(part), m_on(on && when)
            {
                if (m_on)
                    begin(m_part);
            }
            ~Scope()
            {
                if (m_on)
                    end(m_part);
            }
            Scope(const Scope &) = delete;
            Scope &operator=(const Scope &) = delete;
        private:
            Part m_part;
            bool m_on;
        };
    }
}

#endif
