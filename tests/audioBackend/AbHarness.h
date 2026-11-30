// AbHarness.h -- the harness of the back-end scenarios: test signals and game sounds played through one MilesApi back end and the mixed output
// read back.
//
// A back end is anything that implements MilesApi and lets the test read what it mixed; the tests use the replacement
// (src/client/audio/backend/MilesReplacement.h) over its memory sink, driven frame by frame by the test.  A scenario returns its result as a
// row (levels, frame counts, text) plus the PCM it measured.
#ifndef SWG_TESTS_AUDIOBACKEND_ABHARNESS_H
#define SWG_TESTS_AUDIOBACKEND_ABHARNESS_H

#include "Miles.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace AbHarness
{
    // ---- what the scenarios need from a back end ------------------------------------------------------------------------------------------------
    class Backend
    {
    public:
        virtual ~Backend() {}
        virtual const char *name() const = 0;
        virtual const MilesApi *api() const = 0;
        // output frames mixed since the back end opened (stereo 16 bit at the driver's 22050 Hz)
        virtual uint64_t frameCount() = 0;
        virtual std::vector<int16_t> frames(uint64_t first, uint64_t count) = 0;
        virtual void clear() = 0;                         // forget the PCM captured so far (frameCount restarts at 0)
        // lets `count` more output frames be mixed (Miles: waits for its mixer thread; the replacement: renders them)
        virtual void waitFrames(uint64_t count) = 0;
        // one step of a polling loop (Miles: a short sleep; the replacement: a few hundred frames rendered)
        virtual void idle() = 0;
        // the number of output frames between a call and its effect in the output (Miles' pre-mix; 0 for the replacement)
        virtual uint64_t pipelineFrames() const = 0;
    };

    // ---- test signals -----------------------------------------------------------------------------------------------------------------------------
    // a RIFF WAVE image of 16 bit PCM (channels interleaved)
    std::vector<uint8_t> wavImage(const std::vector<int16_t> &samples, int rate, int channels = 1);
    std::vector<int16_t> dc(int frames, int16_t value);
    std::vector<int16_t> ramp(int frames, int step = 8, int base = 0);     // base + step * (i + 1)
    std::vector<int16_t> alternating(int frames, int16_t amplitude);       // -a, +a, -a, ...
    std::vector<int16_t> sine(int frames, double hz, double amplitude, int rate);
    std::vector<int16_t> interleave(const std::vector<int16_t> &left, const std::vector<int16_t> &right);

    // ---- in-memory files for AIL_set_file_callbacks (streams) ---------------------------------------------------------------------------------------
    // The callbacks serve the files registered here; every call is logged ("open name", "read F<n> <bytes> = <got>", "seek F<n> <offset> <type> =
    // <pos>", "close F<n>").
    void addFile(const std::string &name, const std::vector<uint8_t> &bytes);
    void clearFiles();
    std::vector<std::string> fileLog();
    void clearFileLog();
    void installFileCallbacks(const MilesApi *api);

    // ---- measuring ----------------------------------------------------------------------------------------------------------------------------------
    struct Measure
    {
        int left = 0;                  // the most frequent value of the channel (one shots: over the sounding frames, non-zero values)
        int right = 0;
        int frames = 0;                // one shots: frames from the first to the last non-zero frame; steady windows: 0
        double steady = 1.0;           // steady windows: the share of frames equal to (left, right)
        std::vector<int16_t> pcm;      // interleaved stereo
        std::string extra;
    };
    int modeOf(const std::vector<int16_t> &pcm, int channel, bool skipZero);
    Measure analyseOneShot(const std::vector<int16_t> &all);
    Measure analyseSteady(const std::vector<int16_t> &all);
    std::string rampJumps(const Measure &m, int &firstIndex, int &lastIndex);  // the left channel read as a ramp 8 * (i + 1)
    std::string head(const Measure &m, size_t n);                               // the first n left values

    // one 2D voice of a scenario
    struct Voice
    {
        std::vector<uint8_t> image;
        int rate = 22050;
        float left = 1.0f, right = 1.0f;
        int loops = 1;                 // AIL_set_sample_loop_count
        int loopStart = 0, loopEnd = -1;
        bool setBlock = true;
    };

    class Runner
    {
    public:
        explicit Runner(Backend &backend, HDIGDRIVER driver) : m_b(backend), m_driver(driver) {}
        Backend &backend() { return m_b; }
        HDIGDRIVER driver() const { return m_driver; }

        // one shot: the voices are started together under AIL_lock; returns the output from the first to the last non-zero frame
        Measure oneShot(const std::vector<Voice> &voices, bool drainFirst = true);
        // a steady window of `windowFrames` after `apply` (and the pipeline); a window that is not steady yet is measured again (at most 3 times)
        Measure steady(const std::function<void()> &apply, bool constantSignal = true, uint64_t windowFrames = 3528);

        // a looping 2D voice (loop count 0), every parameter set
        HSAMPLE startLoop(const std::vector<uint8_t> &image, float left, float right, int rate = 22050);
        void endLoop(HSAMPLE s);

        // a stream from the in-memory files: opened, levels / rate / loops set, started; null when it cannot be opened
        HSTREAM openStream(const std::string &name, float left, float right, int loops, int loopStart, int loopEnd, bool setBlock);
        // plays a stream until it is done (or `maxFrames` output frames), then closes it; the trimmed output
        Measure streamOneShot(const std::string &name, int loops, int loopStart, int loopEnd, bool setBlock, uint64_t maxFrames, float volume = 1.0f);

    private:
        Backend &m_b;
        HDIGDRIVER m_driver;
    };

    // ---- result rows ------------------------------------------------------------------------------------------------------------------------------
    struct Row
    {
        std::string id;
        int left = 0, right = 0, frames = 0;
        std::string extra;
        std::vector<int16_t> pcm;      // compared between back ends when `comparePcm`
        bool comparePcm = false;
    };
    std::string fmt(const char *format, double value);
    std::string fmtFloatBits(float value);                                  // "%.9g (0x%08x)"
    bool writeRows(const std::string &path, const std::vector<Row> &rows, const std::string &header);
    bool readRows(const std::string &path, std::vector<Row> &rows);
    bool writePcm(const std::string &path, const std::vector<int16_t> &pcm);  // raw interleaved int16 (analysis dumps)
}

#endif
