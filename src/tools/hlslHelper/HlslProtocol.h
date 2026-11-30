// the wire format between the x64 client and the 32-bit HLSL compiler helper.
// HlslProtocol.h
//
//
// A frame = u32 payload length, u32 message type, payload.  A string = u32 length (0xFFFFFFFF: NULL) + bytes.
//   helper -> client  kHello         u32 version, 32 bytes SHA-256 of the s207_r.dll file the helper loaded, string error ("" = ready)
//   client -> helper  kCompile       u32 x87 word (the C runtime's encoding), u32 SSE word, u32 flags, bytes source, string entry point, string profile,
//                                    u32 macro count, count * (string name, string definition)
//   helper -> client  kIncludeOpen   u32 id, u32 include type, string file name              (the compiler asks for an include file)
//   client -> helper  kIncludeData   u32 id, u32 HRESULT, bytes (u32 length + content)
//   helper -> client  kIncludeClose  u32 id                                                  (the compiler is done with the buffer; no answer)
//   helper -> client  kResult        u32 HRESULT, bytes code, bytes error text
//   client -> helper  kQuit
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace HlslProtocol
{
    const uint32_t kVersion = 1;
    const uint32_t kMaximumFrame = 64u << 20;
    const uint32_t kNullString = 0xFFFFFFFFu;

    enum Message : uint32_t
    {
        kHello = 1,
        kCompile = 2,
        kIncludeOpen = 3,
        kIncludeData = 4,
        kIncludeClose = 5,
        kResult = 6,
        kQuit = 7,
    };

    class Writer
    {
    public:
        void u32(uint32_t v);
        void string(const char *s);                      // NULL allowed
        void bytes(const void *data, size_t size);       // u32 length + content
        void raw(const void *data, size_t size);
        const std::vector<uint8_t> &data() const { return m_bytes; }

    private:
        std::vector<uint8_t> m_bytes;
    };

    class Reader
    {
    public:
        Reader(const uint8_t *data, size_t size) : m_data(data), m_size(size), m_ok(true) {}
        uint32_t u32();
        bool string(std::string &out, bool *isNull = nullptr);
        bool bytes(std::vector<uint8_t> &out);
        bool raw(void *out, size_t size);
        bool ok() const { return m_ok; }
        bool atEnd() const { return m_pos == m_size; }

    private:
        const uint8_t *m_data;
        size_t m_size;
        size_t m_pos = 0;
        bool m_ok;
    };

    // One end of the pipe.  The client end (the pipe's server side) is created overlapped so that it can notice the helper process dying; `process` (optional)
    // is waited for together with every transfer.  The helper end is a plain synchronous handle.
    class Channel
    {
    public:
        Channel(HANDLE pipe, HANDLE process, bool overlapped, unsigned timeoutMs) : m_pipe(pipe), m_process(process), m_overlapped(overlapped), m_timeoutMs(timeoutMs) {}
        bool write(Message type, const Writer &payload);
        bool read(Message &type, std::vector<uint8_t> &payload);
        const std::string &failure() const { return m_failure; }
        bool connect();      // overlapped server side: wait for the helper to open its end (or to die)

    private:
        bool transfer(void *buffer, size_t size, bool reading);
        HANDLE m_pipe;
        HANDLE m_process;
        bool m_overlapped;
        unsigned m_timeoutMs;
        std::string m_failure;
    };
}
