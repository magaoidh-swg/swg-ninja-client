// ReplacementBackend.h -- AbHarness::Backend over the Miles replacement (src/client/audio/backend) and a manual memory sink: the test renders
// the output itself, so every scenario is deterministic.
#ifndef SWG_TESTS_AUDIOBACKEND_REPLACEMENTBACKEND_H
#define SWG_TESTS_AUDIOBACKEND_REPLACEMENTBACKEND_H

#include "AbHarness.h"
#include "AudioSink.h"
#include "MilesReplacement.h"

class ReplacementBackend : public AbHarness::Backend
{
public:
    ReplacementBackend() : m_sink(false, 256)
    {
        MilesReplacement::resetForTesting();
        MilesReplacement::setSink(&m_sink);
    }
    ~ReplacementBackend() override
    {
        MilesReplacement::resetForTesting();
        MilesReplacement::setSink(nullptr);
    }
    const char *name() const override { return "replacement"; }
    const MilesApi *api() const override { return MilesReplacement::api(); }
    uint64_t frameCount() override { return m_sink.frameCount(); }
    std::vector<int16_t> frames(uint64_t first, uint64_t count) override { return m_sink.frames(first, count); }
    void clear() override { m_sink.clear(); }
    void waitFrames(uint64_t count) override { m_sink.render(static_cast<uint32_t>(count)); }
    void idle() override { m_sink.render(256); }
    uint64_t pipelineFrames() const override { return 0; }
    MilesBackend::MemorySink &sink() { return m_sink; }

private:
    MilesBackend::MemorySink m_sink;
};

#endif
