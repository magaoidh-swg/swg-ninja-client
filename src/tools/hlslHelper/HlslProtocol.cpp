// see HlslProtocol.h
// HlslProtocol.cpp
//
#include "HlslProtocol.h"

#include <cstring>

namespace HlslProtocol
{
    void Writer::raw(const void *data, size_t size)
    {
        const uint8_t *p = static_cast<const uint8_t *>(data);
        m_bytes.insert(m_bytes.end(), p, p + size);
    }

    void Writer::u32(uint32_t v)
    {
        const uint8_t b[4] = { static_cast<uint8_t>(v), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 24) };
        raw(b, 4);
    }

    void Writer::string(const char *s)
    {
        if (!s)
        {
            u32(kNullString);
            return;
        }
        const size_t n = std::strlen(s);
        u32(static_cast<uint32_t>(n));
        raw(s, n);
    }

    void Writer::bytes(const void *data, size_t size)
    {
        u32(static_cast<uint32_t>(size));
        if (size)
            raw(data, size);
    }

    uint32_t Reader::u32()
    {
        if (!m_ok || m_size - m_pos < 4)
        {
            m_ok = false;
            return 0;
        }
        const uint8_t *p = m_data + m_pos;
        m_pos += 4;
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
    }

    bool Reader::string(std::string &out, bool *isNull)
    {
        const uint32_t n = u32();
        if (isNull)
            *isNull = false;
        if (!m_ok)
            return false;
        if (n == kNullString)
        {
            out.clear();
            if (isNull)
                *isNull = true;
            return true;
        }
        if (m_size - m_pos < n)
        {
            m_ok = false;
            return false;
        }
        out.assign(reinterpret_cast<const char *>(m_data + m_pos), n);
        m_pos += n;
        return true;
    }

    bool Reader::bytes(std::vector<uint8_t> &out)
    {
        const uint32_t n = u32();
        if (!m_ok || m_size - m_pos < n)
        {
            m_ok = false;
            return false;
        }
        out.assign(m_data + m_pos, m_data + m_pos + n);
        m_pos += n;
        return true;
    }

    bool Reader::raw(void *out, size_t size)
    {
        if (!m_ok || m_size - m_pos < size)
        {
            m_ok = false;
            return false;
        }
        std::memcpy(out, m_data + m_pos, size);
        m_pos += size;
        return true;
    }

    bool Channel::connect()
    {
        OVERLAPPED ov = {};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!ov.hEvent)
        {
            m_failure = "CreateEvent failed";
            return false;
        }
        bool connected = false;
        if (ConnectNamedPipe(m_pipe, &ov))
            connected = true;
        else
        {
            const DWORD error = GetLastError();
            if (error == ERROR_PIPE_CONNECTED)
                connected = true;
            else if (error == ERROR_IO_PENDING)
            {
                HANDLE waits[2] = { ov.hEvent, m_process };
                const DWORD r = WaitForMultipleObjects(m_process ? 2 : 1, waits, FALSE, m_timeoutMs);
                if (r == WAIT_OBJECT_0)
                    connected = true;
                else
                {
                    CancelIo(m_pipe);
                    m_failure = r == WAIT_OBJECT_0 + 1 ? "the helper process ended before it connected" : "the helper did not connect in time";
                }
            }
            else
                m_failure = "ConnectNamedPipe failed " + std::to_string(error);
        }
        CloseHandle(ov.hEvent);
        return connected;
    }

    bool Channel::transfer(void *buffer, size_t size, bool reading)
    {
        uint8_t *p = static_cast<uint8_t *>(buffer);
        size_t done = 0;
        while (done < size)
        {
            const DWORD chunk = static_cast<DWORD>(size - done > (1u << 20) ? (1u << 20) : size - done);
            DWORD moved = 0;
            if (!m_overlapped)
            {
                const BOOL ok = reading ? ReadFile(m_pipe, p + done, chunk, &moved, nullptr) : WriteFile(m_pipe, p + done, chunk, &moved, nullptr);
                if (!ok || moved == 0)
                {
                    m_failure = reading ? "the pipe was closed (read)" : "the pipe was closed (write)";
                    return false;
                }
            }
            else
            {
                OVERLAPPED ov = {};
                ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                if (!ov.hEvent)
                {
                    m_failure = "CreateEvent failed";
                    return false;
                }
                const BOOL started = reading ? ReadFile(m_pipe, p + done, chunk, nullptr, &ov) : WriteFile(m_pipe, p + done, chunk, nullptr, &ov);
                bool failed = false;
                if (!started)
                {
                    if (GetLastError() != ERROR_IO_PENDING)
                    {
                        m_failure = reading ? "the pipe was closed (read)" : "the pipe was closed (write)";
                        failed = true;
                    }
                    else
                    {
                        HANDLE waits[2] = { ov.hEvent, m_process };
                        const DWORD r = WaitForMultipleObjects(m_process ? 2 : 1, waits, FALSE, m_timeoutMs);
                        if (r != WAIT_OBJECT_0)
                        {
                            CancelIo(m_pipe);
                            GetOverlappedResult(m_pipe, &ov, &moved, TRUE);
                            m_failure = r == WAIT_OBJECT_0 + 1 ? "the helper process ended" : "the helper did not answer in time";
                            failed = true;
                        }
                    }
                }
                if (!failed && !GetOverlappedResult(m_pipe, &ov, &moved, FALSE))
                {
                    const DWORD error = GetLastError();
                    m_failure = error == ERROR_BROKEN_PIPE || error == ERROR_PIPE_NOT_CONNECTED ? "the helper ended (the pipe was closed)" : "the pipe failed, error " + std::to_string(error);
                    failed = true;
                }
                CloseHandle(ov.hEvent);
                if (failed || moved == 0)
                {
                    if (m_failure.empty())
                        m_failure = "the pipe failed";
                    return false;
                }
            }
            done += moved;
        }
        return true;
    }

    bool Channel::write(Message type, const Writer &payload)
    {
        const std::vector<uint8_t> &body = payload.data();
        Writer header;
        header.u32(static_cast<uint32_t>(body.size()));
        header.u32(static_cast<uint32_t>(type));
        std::vector<uint8_t> frame = header.data();
        frame.insert(frame.end(), body.begin(), body.end());
        return transfer(frame.data(), frame.size(), false);
    }

    bool Channel::read(Message &type, std::vector<uint8_t> &payload)
    {
        uint8_t header[8];
        if (!transfer(header, sizeof(header), true))
            return false;
        Reader r(header, sizeof(header));
        const uint32_t length = r.u32();
        type = static_cast<Message>(r.u32());
        if (length > kMaximumFrame)
        {
            m_failure = "a frame is too long";
            return false;
        }
        payload.resize(length);
        return length == 0 || transfer(payload.data(), length, true);
    }
}
