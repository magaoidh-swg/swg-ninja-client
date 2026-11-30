// MilesStream.h -- the stream voices of the Miles replacement back end: WAV PCM and MP3 files read through the client's file callbacks
// AIL_open_stream.
#ifndef SWG_CLIENT_AUDIO_BACKEND_MILESSTREAM_H
#define SWG_CLIENT_AUDIO_BACKEND_MILESSTREAM_H

#include "Miles.h"
#include "MilesMixer.h"
#include "Mp3Decoder.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace MilesBackend
{
    struct FileCallbacks
    {
        MilesFileOpenCallback open = nullptr;
        MilesFileCloseCallback close = nullptr;
        MilesFileSeekCallback seek = nullptr;
        MilesFileReadCallback read = nullptr;
    };

    class StreamSource : public FrameSource
    {
    public:
        StreamSource();
        ~StreamSource() override;

        // AIL_open_stream: opens `name` through the callbacks and reads the headers; false (the file closed again) when it is not a playable
        // 16-bit PCM WAV or an MPEG audio file.  `error` receives Miles-like text.
        bool open(const FileCallbacks &callbacks, const char *name, std::string &error);
        void close();                                    // the file callback close (AIL_close_stream)

        int channels() const override { return m_channels; }
        bool next(int16_t *frame) override;

        uint32_t rate() const { return m_rate; }
        uint32_t totalMilliseconds() const;
        uint32_t currentMilliseconds(int32_t playbackRate) const;
        uint32_t totalMillisecondsAt(int32_t playbackRate) const;
        void setLoops(int32_t count) { m_loopCount = count; }
        void setLoopBlock(int32_t startBytes, int32_t endBytes)
        {
            m_loopStart = startBytes;
            m_loopEnd = endBytes;
            m_resolvedStart = m_resolvedEnd = -1;
        }
        // the start of the stream (AIL_start_stream): the first pass from the beginning
        void restart();
        // AIL_set_stream_ms_position
        void seekMilliseconds(int32_t ms);
        // the reads of the first service and the refills: called with the back end's lock held, on the thread that services
        void service();
        bool isMp3() const { return m_mp3; }
        bool initialReadsDone() const { return m_initialDone; }
        uint64_t bytesRead() const { return m_bytesRead; }
        uint32_t blockBytes() const { return m_block; }
        // the bytes of the file the stream holds now (WAV: its window of the data chunk; MP3: the compressed bytes read), for the tests
        size_t cachedBytes() const { return m_cache.size(); }

    private:
        bool readBytes(uint32_t bytes);                 // appends up to `bytes` of the file at the read position to the cache
        void initialReads();
        bool ensureFrames(uint64_t frames);             // WAV: data frame `frames - 1` in the window (reads synchronously when the service was late)
        void reposition(uint64_t dataByte);             // WAV: an empty window at `dataByte` of the data chunk, the file seeked there
        void dropConsumed();                            // WAV: drop the bytes behind the read position in steps of four blocks
        bool decodeNext();                              // MP3: one more frame decoded into the PCM cache
        void startPass(uint32_t frame);
        uint32_t frameOfByte(int64_t bytes, bool end) const;   // MP3 loop block byte offset -> the sample where the pass ends / the loop restarts

        FileCallbacks m_cb;
        uint32_t m_file;
        bool m_fileOpen;
        bool m_mp3;
        int m_channels;
        uint32_t m_rate;
        uint32_t m_align;
        // WAV
        uint32_t m_dataOffset;
        uint32_t m_dataBytes;
        // MP3
        uint32_t m_fileBytes;
        uint32_t m_kbps;
        std::unique_ptr<Mp3Decoder> m_decoder;
        size_t m_decodePos;                             // byte offset in m_cache of the next undecoded byte
        std::vector<Mp3FrameInfo> m_frames;             // decoded frames: offset in the file, samples
        std::vector<uint64_t> m_frameFirstSample;
        std::vector<int16_t> m_pcm;                     // decoded PCM (interleaved)
        bool m_decodeEnded;
        // the file bytes held (WAV: the window [m_cacheBase, m_cacheBase + size) of the data chunk; MP3: the whole file read so far from offset 0)
        std::vector<uint8_t> m_cache;
        uint64_t m_cacheBase = 0;                       // WAV: the data-chunk offset of m_cache[0]
        uint64_t m_readPos = 0;                         // WAV: the data-chunk offset of the next file read (m_cacheBase + m_cache.size())
        uint64_t m_bytesRead;                           // every byte read (re-reads after a jump included)
        uint32_t m_block;
        int m_initialBlocks;
        bool m_initialDone;
        bool m_halves;
        // playback
        int32_t m_loopCount;
        int32_t m_loopStart, m_loopEnd;
        int64_t m_resolvedStart = -1, m_resolvedEnd = -1;   // MP3: the loop points in samples once the frames that hold them are decoded
        LoopPlan m_plan;
        uint32_t m_cursor;                              // the data frame the next read returns
        int32_t m_pass;
        bool m_forceLast;
        bool m_started;
    };
}

#endif
