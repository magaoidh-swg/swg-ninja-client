// MilesTraceReplayer.h -- plays a recorded Miles call trace (src/client/audio/MilesTrace.h format) on any MilesApi, with the trace's timing:
// the same input for two back ends, so their answers and their mixed output can be compared.
//
// What is replayed: every AIL_ line of the main thread ("m"), in order, at its recorded time (or as the caller's clock says: a test with a
// manual memory sink renders the audio up to each call's time instead of sleeping, which makes the replay deterministic).  The trace's
// handle labels (D1, P3, S12, T1, M2, L1) are bound to the handles the target returns; provider enumeration cookies likewise.  Sample images
// ({wav ... len=N fnv=H}) and stream files come from resolvers the caller provides (the client install); "cb" arguments install the
// replayer's own callbacks (it counts the end-of-sample / stream callbacks and serves the file callbacks from the file resolver).  The cb:
// lines of the trace are the original back end's own actions and are not replayed -- the target produces its own.  A call whose handle the
// trace never labelled (0x... -- a handle of an earlier run) or whose image cannot be resolved is skipped and counted.
#ifndef SWG_CLIENT_AUDIO_BACKEND_MILESTRACEREPLAYER_H
#define SWG_CLIENT_AUDIO_BACKEND_MILESTRACEREPLAYER_H

#include "Miles.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace MilesBackend
{
    struct TraceCall
    {
        uint64_t sequence = 0;
        double ms = 0.0;
        std::string thread;                         // "m", "t1", ...
        std::string text;                           // the call as written
        std::string name;                           // AIL_xxx or cb:xxx
        std::vector<std::string> args;
        std::string result;                         // after " = " (empty when none)
        std::map<std::string, std::string> outs;    // " key=value" after the call
    };

    // one line "seq<TAB>ms<TAB>thread<TAB>call" (false for comments and malformed lines)
    bool parseTraceLine(const std::string &line, TraceCall &out);
    // the call text alone: "AIL_x(a, b) = r k=v ..."
    bool parseCallText(const std::string &text, TraceCall &out);
    bool readTrace(const std::string &path, std::vector<TraceCall> &calls, std::string *error);
    // an image token {wav ... len=N fnv=H} / {mp3 len=N fnv=H} / {data len=N fnv=H}
    bool parseImageToken(const std::string &token, uint32_t &length, uint32_t &fnv);
    uint32_t fnv1a32(const void *data, size_t size);

    class TraceReplayer
    {
    public:
        typedef std::function<bool(uint32_t length, uint32_t fnv, std::vector<uint8_t> &bytes)> ImageResolver;
        typedef std::function<bool(const std::string &name, std::vector<uint8_t> &bytes)> FileResolver;

        struct Options
        {
            // called before each replayed call with its trace time in ms (since the trace began); the default sleeps until then, scaled by
            // `speed` (0 = no waiting at all)
            std::function<void(double ms)> waitUntil;
            double speed = 1.0;
            bool replayOtherThreads = false;        // also the AIL_ lines of other threads (on the replaying thread, in order)
        };

        struct Result
        {
            size_t replayed = 0;
            size_t skipped = 0;                     // unknown handles, unresolved images, lines that do not parse
            std::vector<std::string> notes;         // why calls were skipped (first 50)
            uint32_t eos = 0, eos3d = 0, streamCallbacks = 0;
            uint32_t fileOpens = 0, fileReads = 0;
        };

        TraceReplayer(const MilesApi *api, ImageResolver images, FileResolver files);
        ~TraceReplayer();

        bool replay(const std::vector<TraceCall> &calls, const Options &options, std::string *error);
        const Result &result() const { return m_result; }
        // the handle the target returned for a trace label (0 when unknown)
        MilesHandle handleOf(const std::string &label) const;

    private:
        bool replayOne(const TraceCall &c);
        bool handleArg(const std::string &token, MilesHandle &out);
        const std::vector<uint8_t> *image(const std::string &token);
        void skip(const TraceCall &c, const std::string &why);

        const MilesApi *m_api;
        ImageResolver m_images;
        FileResolver m_files;
        std::map<std::string, MilesHandle> m_labels;
        std::map<uint32_t, HPROENUM> m_cookies;     // trace cookie -> target cookie
        std::map<uint64_t, std::unique_ptr<std::vector<uint8_t>>> m_imageCache;
        std::vector<std::unique_ptr<std::string>> m_strings;
        Result m_result;
    };
}

#endif
