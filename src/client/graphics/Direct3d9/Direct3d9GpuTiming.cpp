// Direct3d9GpuTiming.cpp -- see Direct3d9GpuTiming.h (improvement, measurement only, no counterpart in the original).
#include "Direct3d9Internal.h"
#include "Direct3d9GpuTiming.h"
#include "Direct3d9TestSwitches.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace Direct3d9
{
    namespace GpuTiming
    {
        bool on = false;

        namespace
        {
            const int kFrames = 6;                  // frames in flight: a frame's results are read kFrames frames later
            const int kStamps = 48;                 // timestamps of one frame (2 for the frame, 2 per timed run of a part)
            const size_t kKept = 200000;            // values kept per part (a long run keeps its first ones)

            struct Interval
            {
                int part, first, last;              // indices of the frame's timestamps
            };

            struct Frame
            {
                IDirect3DQuery9 *disjoint = nullptr, *frequency = nullptr;
                IDirect3DQuery9 *stamps[kStamps] = {};
                int used = 0;
                Interval intervals[kStamps / 2] = {};
                int intervalCount = 0;
                bool pending = false;               // issued, not read yet
            };

            Frame s_frames[kFrames];
            int s_next = 0;
            bool s_inFrame = false;
            int s_open[P_count] = {};               // the timestamp index of a part's open run in this frame, -1 none
            bool s_ready = false;                   // the queries of this device exist
            bool s_refused = false;                 // the device refused: nothing is queried again until the next install
            ReconDvGpuTiming s_totals = {};
            std::vector<float> s_values[P_count];

            const char *partName(int p)
            {
                switch (p)
                {
                case P_frame: return "frame";
                case P_composite: return "composite";
                case P_shadows: return "shadows";
                case P_hdrConvert: return "hdrConvert";
                default: return "post";
                }
            }

            template <class T> void releaseAndClear(T *&p)
            {
                if (p)
                {
                    p->Release();
                    p = nullptr;
                }
            }

            void releaseQueries()
            {
                for (Frame &f : s_frames)
                {
                    if (f.pending)
                        ++s_totals.dropped;
                    releaseAndClear(f.disjoint);
                    releaseAndClear(f.frequency);
                    for (IDirect3DQuery9 *&q : f.stamps)
                        releaseAndClear(q);
                    f = Frame();
                }
                s_ready = false;
                s_inFrame = false;
                s_next = 0;
            }

            void refuse(const char *why)
            {
                releaseQueries();
                s_refused = true;
                s_totals.state = 2;
                improvementReport(nullptr, "test switch SWG_DV_GPU_TIMING: refused, %s: no GPU time is measured (nothing is queried any more)", why);
            }

            // one query of `type`, or null (the caller refuses)
            IDirect3DQuery9 *make(D3DQUERYTYPE type)
            {
                IDirect3DQuery9 *q = nullptr;
                if (FAILED(device->CreateQuery(type, &q)))
                    return nullptr;
                return q;
            }

            int stamp(Frame &f)
            {
                if (f.used >= kStamps)
                    return -1;
                f.stamps[f.used]->Issue(D3DISSUE_END);
                return f.used++;
            }

            // the results of a frame: 1 read, 0 not there yet, -1 failed (dropped)
            int collect(Frame &f, bool flush)
            {
                const DWORD flags = flush ? D3DGETDATA_FLUSH : 0u;
                BOOL disjoint = FALSE;
                HRESULT hr = f.disjoint->GetData(&disjoint, sizeof disjoint, flags);
                for (int spin = 0; flush && hr == S_FALSE && spin < 1000000; ++spin)
                    hr = f.disjoint->GetData(&disjoint, sizeof disjoint, flags);
                if (hr == S_FALSE)
                    return 0;
                if (FAILED(hr))
                    return -1;
                if (disjoint)
                {
                    ++s_totals.disjoint;
                    return 1;
                }
                UINT64 frequency = 0;
                if (f.frequency->GetData(&frequency, sizeof frequency, flags) != S_OK || frequency == 0)
                    return -1;
                std::vector<UINT64> t(static_cast<size_t>(f.used));
                for (int i = 0; i < f.used; ++i)
                    if (f.stamps[i]->GetData(&t[static_cast<size_t>(i)], sizeof(UINT64), flags) != S_OK)
                        return -1;
                s_totals.frequencyHz = static_cast<double>(frequency);
                double sum[P_count] = {};
                bool ran[P_count] = {};
                for (int i = 0; i < f.intervalCount; ++i)
                {
                    const Interval &v = f.intervals[i];
                    const UINT64 a = t[static_cast<size_t>(v.first)], b = t[static_cast<size_t>(v.last)];
                    sum[v.part] += b >= a ? static_cast<double>(b - a) * 1000.0 / static_cast<double>(frequency) : 0.0;
                    ran[v.part] = true;
                    ++s_totals.parts[v.part].intervals;
                }
                for (int p = 0; p < P_count; ++p)
                    if (ran[p])
                    {
                        ++s_totals.parts[p].frames;
                        if (s_values[p].size() < kKept)
                            s_values[p].push_back(static_cast<float>(sum[p]));
                    }
                ++s_totals.framesRead;
                return 1;
            }

            void collectPending(bool flush)
            {
                // oldest first: the slot after the next one to be used
                for (int k = 0; k < kFrames; ++k)
                {
                    Frame &f = s_frames[(s_next + k) % kFrames];
                    if (!f.pending)
                        continue;
                    const int r = collect(f, flush);
                    if (r == 0 && !flush)
                        continue;
                    if (r <= 0)
                        ++s_totals.dropped;
                    f.pending = false;
                }
            }

            void summarise(ReconDvGpuPartTiming &out, const std::vector<float> &values)
            {
                out.meanMs = out.medianMs = out.maxMs = 0.0;
                if (values.empty())
                    return;
                std::vector<float> v = values;
                double sum = 0.0;
                for (float x : v)
                    sum += x;
                out.meanMs = sum / static_cast<double>(v.size());
                std::sort(v.begin(), v.end());
                const size_t n = v.size();
                out.medianMs = n % 2 ? v[n / 2] : 0.5 * (static_cast<double>(v[n / 2 - 1]) + v[n / 2]);
                out.maxMs = v.back();
            }
        }

        void configure()
        {
            releaseQueries();
            on = TestSwitches::flag("SWG_DV_GPU_TIMING");
            s_refused = false;
            s_totals = ReconDvGpuTiming();
            s_totals.state = on ? 1 : 0;
            for (std::vector<float> &v : s_values)
                v.clear();
            for (int &o : s_open)
                o = -1;
            if (on)
                improvementReport(nullptr, "test switch SWG_DV_GPU_TIMING: GPU timestamps of the frame, the composite, the soft shadows' passes and the post pass");
        }

        void deviceCreated()
        {
            if (!on || s_refused || !device)
                return;
            releaseQueries();
            const D3DQUERYTYPE types[3] = { D3DQUERYTYPE_TIMESTAMPDISJOINT, D3DQUERYTYPE_TIMESTAMPFREQ, D3DQUERYTYPE_TIMESTAMP };
            const char *names[3] = { "TIMESTAMPDISJOINT", "TIMESTAMPFREQ", "TIMESTAMP" };
            for (int i = 0; i < 3; ++i)
                if (FAILED(device->CreateQuery(types[i], nullptr)))
                {
                    char why[96];
                    std::snprintf(why, sizeof why, "the device has no %s queries", names[i]);
                    refuse(why);
                    return;
                }
            for (Frame &f : s_frames)
            {
                f.disjoint = make(D3DQUERYTYPE_TIMESTAMPDISJOINT);
                f.frequency = make(D3DQUERYTYPE_TIMESTAMPFREQ);
                bool all = f.disjoint && f.frequency;
                for (int i = 0; all && i < kStamps; ++i)
                    all = (f.stamps[i] = make(D3DQUERYTYPE_TIMESTAMP)) != nullptr;
                if (!all)
                {
                    refuse("the device answered for the query types but handed back no query object");
                    return;
                }
            }
            s_ready = true;
        }

        void deviceLost()
        {
            if (on)
                releaseQueries();
        }

        void beginScene()
        {
            if (!s_ready || s_inFrame)
                return;
            Frame &f = s_frames[s_next];
            if (f.pending)
            {
                const int r = collect(f, false);
                if (r <= 0)
                    ++s_totals.dropped;            // not there a ring later, or failed
                f.pending = false;
            }
            f.used = 0;
            f.intervalCount = 0;
            for (int &o : s_open)
                o = -1;
            f.disjoint->Issue(D3DISSUE_BEGIN);
            s_open[P_frame] = stamp(f);
            s_inFrame = true;
        }

        void begin(Part part)
        {
            if (!s_inFrame || part == P_frame)
                return;
            Frame &f = s_frames[s_next];
            // room for this run's two stamps, an enclosing run's end and the frame's closing stamp
            s_open[part] = f.used + 4 <= kStamps ? stamp(f) : -1;
            if (s_open[part] < 0)
                ++s_totals.untimed;
        }

        void end(Part part)
        {
            if (!s_inFrame || part == P_frame || s_open[part] < 0)
                return;
            Frame &f = s_frames[s_next];
            const int last = stamp(f);
            if (last >= 0 && f.intervalCount < kStamps / 2)
            {
                f.intervals[f.intervalCount++] = { part, s_open[part], last };
                // measured (the system's Direct3D 9 on NVIDIA): without a flush here the end stamp waits in the driver's command buffer until the
                // Present, and the part's interval holds the CPU's time to the end of the frame (3 ms for a composite DXVK times at 0.02 ms).  GetData
                // with D3DGETDATA_FLUSH and no data sends the commands so far to the GPU and returns at once: no wait, the result is read a ring later.
                f.stamps[last]->GetData(nullptr, 0, D3DGETDATA_FLUSH);
            }
            else
                ++s_totals.untimed;
            s_open[part] = -1;
        }

        void beforePresent()
        {
            if (!s_inFrame)
                return;
            Frame &f = s_frames[s_next];
            // the frame's closing stamp (begin() leaves room for it)
            const int last = stamp(f);
            if (last >= 0 && s_open[P_frame] >= 0 && f.intervalCount < kStamps / 2)
                f.intervals[f.intervalCount++] = { P_frame, s_open[P_frame], last };
            f.frequency->Issue(D3DISSUE_END);
            f.disjoint->Issue(D3DISSUE_END);
            f.pending = true;
            ++s_totals.framesBracketed;
            s_inFrame = false;
            s_next = (s_next + 1) % kFrames;
        }

        void remove()
        {
            if (!on)
                return;
            if (s_ready)
            {
                if (s_inFrame)
                {
                    // a frame that never presented: closed, so its queries end
                    s_frames[s_next].disjoint->Issue(D3DISSUE_END);
                    s_inFrame = false;
                }
                collectPending(true);
            }
            ReconDvGpuTiming t = s_totals;
            std::string text;
            for (int p = 0; p < P_count; ++p)
            {
                summarise(t.parts[p], s_values[p]);
                char item[192];
                if (t.parts[p].frames)
                    std::snprintf(item, sizeof item, "%s%s mean %.4f median %.4f max %.4f ms (%u frames, %u runs)", text.empty() ? "" : "; ", partName(p),
                                  t.parts[p].meanMs, t.parts[p].medianMs, t.parts[p].maxMs, t.parts[p].frames, t.parts[p].intervals);
                else
                    std::snprintf(item, sizeof item, "%s%s not run", text.empty() ? "" : "; ", partName(p));
                text += item;
            }
            if (s_totals.state == 1)
                improvementReport(nullptr, "test switch SWG_DV_GPU_TIMING: GPU time per frame: %s; %u frames bracketed, %u read, %u disjoint, %u dropped, %u runs "
                                  "untimed; timestamp frequency %.0f Hz", text.c_str(), t.framesBracketed, t.framesRead, t.disjoint, t.dropped, t.untimed,
                                  t.frequencyHz);
            releaseQueries();
        }

        int statistics(ReconDvGpuTiming *info, bool flush)
        {
            if (!info || info->size < sizeof(ReconDvGpuTiming))
                return 0;
            if (flush && s_ready && !s_inFrame)
                collectPending(true);
            ReconDvGpuTiming t = s_totals;
            for (int p = 0; p < P_count; ++p)
                summarise(t.parts[p], s_values[p]);
            t.size = info->size;
            *info = t;
            return 1;
        }
    }
}

// Measurement export, not in the original: the GPU timing of SWG_DV_GPU_TIMING (DvTestApi.h, Direct3d9GpuTiming.h).
extern "C" __declspec(dllexport) int __cdecl Recon_DvGetGpuTiming(ReconDvGpuTiming *info, int flush)
{
    return Direct3d9::GpuTiming::statistics(info, flush != 0);
}
static_assert(std::is_same<decltype(&Recon_DvGetGpuTiming), ReconDvGetGpuTimingFunction>::value, "Recon_DvGetGpuTiming is a ReconDvGetGpuTimingFunction");
