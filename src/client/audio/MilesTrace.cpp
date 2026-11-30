// MilesTrace.cpp -- see MilesTrace.h.
#include "MilesTrace.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace
{
    // ---- state (all guarded by s_mutex, except s_inner which is written only by begin) --------------------------------------
    std::mutex       s_mutex;
    const MilesApi  *s_inner = nullptr;
    MilesApi         s_table;
    bool             s_tableBuilt = false;
    FILE            *s_file = nullptr;
    std::vector<char> s_fileBuffer;
    uint64_t         s_lines = 0;
    std::chrono::steady_clock::time_point s_start;
    std::chrono::steady_clock::time_point s_lastFlush;
    DWORD            s_mainThread = 0;
    std::map<DWORD, int> s_threads;
    std::map<MilesHandle, std::string> s_labels;
    int              s_next[6] = { 0, 0, 0, 0, 0, 0 };
    std::map<std::string, uint64_t> s_counts;

    // the client's callbacks (the table hands Miles the trampolines below)
    std::map<MilesHandle, MilesSampleCallback>   s_eos2d;
    std::map<MilesHandle, Miles3DSampleCallback> s_eos3d;
    std::map<MilesHandle, MilesStreamCallback>   s_eosStream;
    MilesFileOpenCallback  s_fileOpen = nullptr;
    MilesFileCloseCallback s_fileClose = nullptr;
    MilesFileSeekCallback  s_fileSeek = nullptr;
    MilesFileReadCallback  s_fileRead = nullptr;

    // the AIL_ call the current thread is inside (callbacks nested in it name it)
    thread_local const char *t_current = nullptr;

    struct CallScope
    {
        explicit CallScope(const char *name) : previous(t_current) { t_current = name; }
        ~CallScope() { t_current = previous; }
        const char *previous;
    private:
        CallScope(const CallScope &);
        CallScope &operator=(const CallScope &);
    };

    enum Kind { K_driver = 0, K_provider, K_listener, K_sample, K_sample3d, K_stream };
    const char cms_kindLetter[6] = { 'D', 'P', 'L', 'S', 'T', 'M' };

    // ---- formatting helpers (called with s_mutex held) ----------------------------------------------------------------------
    std::string hexHandle(MilesHandle h)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "0x%llx", static_cast<unsigned long long>(static_cast<uintptr_t>(h)));
        return buffer;
    }

    std::string labelOf(MilesHandle h)
    {
        if (h == 0)
            return "0";
        const std::map<MilesHandle, std::string>::const_iterator it = s_labels.find(h);
        return it != s_labels.end() ? it->second : hexHandle(h);
    }

    std::string newLabel(MilesHandle h, Kind kind)
    {
        if (h == 0)
            return "0";
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%c%d", cms_kindLetter[kind], ++s_next[kind]);
        s_labels[h] = buffer;
        return buffer;
    }

    // providers keep their label when they are enumerated again
    std::string providerLabel(MilesHandle h)
    {
        if (h == 0)
            return "0";
        const std::map<MilesHandle, std::string>::const_iterator it = s_labels.find(h);
        return it != s_labels.end() ? it->second : newLabel(h, K_provider);
    }

    void forget(MilesHandle h) { s_labels.erase(h); }

    std::string floatText(float v)
    {
        if (std::isnan(v))
            return "nan";
        if (std::isinf(v))
            return v < 0.0f ? "-inf" : "inf";
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(v));
        return buffer;
    }

    std::string quoted(const char *s)
    {
        if (s == nullptr)
            return "null";
        std::string out = "\"";
        for (const char *p = s; *p != '\0' && p - s < 400; ++p)
        {
            const unsigned char c = static_cast<unsigned char>(*p);
            if (c == '"' || c == '\\')
            {
                out += '\\';
                out += static_cast<char>(c);
            }
            else if (c < 0x20)
            {
                char e[8];
                std::snprintf(e, sizeof(e), "\\x%02x", c);
                out += e;
            }
            else out += static_cast<char>(c);
        }
        out += '"';
        return out;
    }

    uint32_t le32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24); }
    uint16_t le16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

    uint32_t fnv1a(const uint8_t *p, size_t n)
    {
        uint32_t h = 0x811c9dc5u;
        for (size_t i = 0; i < n; ++i)
        {
            h ^= p[i];
            h *= 0x01000193u;
        }
        return h;
    }

    // bytes from `p` that can be read (committed, readable pages); used when a call passes an image without its size
    uint64_t readableBytes(const void *p)
    {
        uint64_t total = 0;
        const uint8_t *at = static_cast<const uint8_t *>(p);
        for (int regions = 0; regions < 64; ++regions)
        {
            MEMORY_BASIC_INFORMATION info;
            if (VirtualQuery(at, &info, sizeof(info)) != sizeof(info) || info.State != MEM_COMMIT
                || (info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0
                || (info.Protect & PAGE_GUARD) != 0)
                break;
            const uint8_t *end = static_cast<const uint8_t *>(info.BaseAddress) + info.RegionSize;
            total += static_cast<uint64_t>(end - at);
            at = end;
        }
        return total;
    }

    // a sample file image: `size` < 0 when the call does not pass one (the RIFF header then gives the length, bounded by the
    // readable memory)
    std::string describeImage(const void *data, int64_t size)
    {
        if (data == nullptr)
            return "null";
        const uint8_t *b = static_cast<const uint8_t *>(data);
        char buffer[200];
        const uint64_t readable = size < 0 ? readableBytes(data) : static_cast<uint64_t>(size);
        if (size < 0 && readable < 12)
            return "{data len=? unreadable}";
        const bool riff = readable >= 12 && std::memcmp(b, "RIFF", 4) == 0 && std::memcmp(b + 8, "WAVE", 4) == 0;
        if (riff)
        {
            uint64_t riffLength = static_cast<uint64_t>(le32(b + 4)) + 8u;
            if (size < 0 && riffLength > readable)
                riffLength = readable;
            const uint64_t length = size >= 0 ? static_cast<uint64_t>(size) : riffLength;
            const uint64_t walk = length < riffLength ? length : riffLength;
            unsigned tag = 0, channels = 0, bits = 0;
            uint32_t rate = 0, dataBytes = 0;
            uint64_t o = 12;
            while (o + 8 <= walk)
            {
                const uint32_t chunk = le32(b + o + 4);
                if (std::memcmp(b + o, "fmt ", 4) == 0 && o + 8 + 16 <= walk)
                {
                    tag = le16(b + o + 8);
                    channels = le16(b + o + 10);
                    rate = le32(b + o + 12);
                    bits = le16(b + o + 22);
                }
                else if (std::memcmp(b + o, "data", 4) == 0)
                {
                    dataBytes = chunk;
                }
                o += 8u + chunk + (chunk & 1u);
            }
            std::snprintf(buffer, sizeof(buffer), "{wav fmt=%u ch=%u rate=%u bits=%u data=%u len=%llu fnv=%08x}", tag, channels, rate, bits,
                          dataBytes, static_cast<unsigned long long>(length), fnv1a(b, static_cast<size_t>(length)));
            return buffer;
        }
        if (size < 0)
        {
            std::snprintf(buffer, sizeof(buffer), "{data len=? head=%02x%02x%02x%02x}", b[0], b[1], b[2], b[3]);
            return buffer;
        }
        const bool mp3 = (size >= 3 && std::memcmp(b, "ID3", 3) == 0) || (size >= 2 && b[0] == 0xff && (b[1] & 0xe0) == 0xe0);
        std::snprintf(buffer, sizeof(buffer), "{%s len=%llu fnv=%08x}", mp3 ? "mp3" : "data", static_cast<unsigned long long>(size),
                      fnv1a(b, static_cast<size_t>(size)));
        return buffer;
    }

    std::string threadLabel()
    {
        const DWORD id = GetCurrentThreadId();
        if (id == s_mainThread)
            return "m";
        std::map<DWORD, int>::iterator it = s_threads.find(id);
        if (it == s_threads.end())
            it = s_threads.insert(std::make_pair(id, static_cast<int>(s_threads.size()) + 1)).first;
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "t%d", it->second);
        return buffer;
    }

    // One record: locks the trace for its lifetime and writes the line when it goes out of scope.  Construct it AFTER the
    // forwarded call returned (never hold the trace lock while Miles runs: its mixer thread calls the trampolines below).
    class Rec
    {
    public:
        explicit Rec(const char *name) : m_lock(s_mutex), m_on(s_file != nullptr), m_open(true), m_sep(false), m_name(name)
        {
            if (!m_on)
                return;
            m_text.reserve(160);
            m_text = name;
            m_text += '(';
        }
        ~Rec()
        {
            if (m_on)
                finish();
        }
        explicit operator bool() const { return m_on; }

        Rec &h(MilesHandle v) { return add(labelOf(v)); }
        Rec &text(const std::string &v) { return add(v); }
        Rec &i(int64_t v)
        {
            char b[32];
            std::snprintf(b, sizeof(b), "%lld", static_cast<long long>(v));
            return add(b);
        }
        Rec &u(uint64_t v)
        {
            char b[32];
            std::snprintf(b, sizeof(b), "%llu", static_cast<unsigned long long>(v));
            return add(b);
        }
        Rec &x(uint64_t v)
        {
            char b[32];
            std::snprintf(b, sizeof(b), "0x%llx", static_cast<unsigned long long>(v));
            return add(b);
        }
        Rec &f(float v) { return add(floatText(v)); }
        Rec &s(const char *v) { return add(quoted(v)); }
        Rec &cb(const void *p) { return add(p ? "cb" : "null"); }
        Rec &image(const void *p, int64_t size) { return add(describeImage(p, size)); }
        // " = <value>"
        Rec &ret()
        {
            close();
            m_text += " = ";
            m_sep = false;
            return *this;
        }
        // " key=<value>"
        Rec &out(const char *key)
        {
            close();
            m_text += ' ';
            m_text += key;
            m_text += '=';
            m_sep = false;
            return *this;
        }

    private:
        Rec(const Rec &);
        Rec &operator=(const Rec &);

        Rec &add(const std::string &v)
        {
            if (!m_on)
                return *this;
            if (m_sep)
                m_text += ", ";
            m_text += v;
            m_sep = true;
            return *this;
        }
        void close()
        {
            if (m_open)
            {
                m_text += ')';
                m_open = false;
            }
        }
        void finish()
        {
            close();
            if (m_name[0] == 'c' && m_name[1] == 'b' && t_current != nullptr)
            {
                m_text += " during=";
                m_text += t_current;
            }
            ++s_counts[m_name];
            const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
            const double ms = std::chrono::duration<double, std::milli>(now - s_start).count();
            ++s_lines;
            std::fprintf(s_file, "%llu\t%.3f\t%s\t%s\n", static_cast<unsigned long long>(s_lines), ms, threadLabel().c_str(), m_text.c_str());
            // flushed twice a second, and at the client's last calls (Audio::remove: the driver closed, Miles shut down)
            if (now - s_lastFlush > std::chrono::milliseconds(500) || std::strcmp(m_name, "AIL_shutdown") == 0
                || std::strcmp(m_name, "AIL_close_digital_driver") == 0)
            {
                std::fflush(s_file);
                s_lastFlush = now;
            }
        }

        std::unique_lock<std::mutex> m_lock;
        bool        m_on;
        bool        m_open;
        bool        m_sep;
        const char *m_name;
        std::string m_text;
    };

    // ---- callbacks from Miles into the client ----------------------------------------------------------------------------
    template <class Callback>
    Callback findCallback(const std::map<MilesHandle, Callback> &map, MilesHandle h)
    {
        const typename std::map<MilesHandle, Callback>::const_iterator it = map.find(h);
        return it != map.end() ? it->second : nullptr;
    }

    void MILESCALL cbEos2d(HSAMPLE sample)
    {
        MilesSampleCallback client = nullptr;
        {
            Rec r("cb:EOS");
            r.h(sample);
            client = findCallback(s_eos2d, sample);
        }
        if (client) client(sample);
    }
    void MILESCALL cbEos3d(H3DSAMPLE sample)
    {
        Miles3DSampleCallback client = nullptr;
        {
            Rec r("cb:3D_EOS");
            r.h(sample);
            client = findCallback(s_eos3d, sample);
        }
        if (client) client(sample);
    }
    void MILESCALL cbEosStream(HSTREAM stream)
    {
        MilesStreamCallback client = nullptr;
        {
            Rec r("cb:stream");
            r.h(stream);
            client = findCallback(s_eosStream, stream);
        }
        if (client) client(stream);
    }
    MilesFileOpenCallback  clientFileOpen()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        return s_fileOpen;
    }
    MilesFileCloseCallback clientFileClose()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        return s_fileClose;
    }
    MilesFileSeekCallback  clientFileSeek()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        return s_fileSeek;
    }
    MilesFileReadCallback  clientFileRead()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        return s_fileRead;
    }

    uint32_t MILESCALL cbFileOpen(const char *name, uint32_t *fileHandle)
    {
        const MilesFileOpenCallback client = clientFileOpen();
        const uint32_t result = client ? client(name, fileHandle) : 0;
        Rec r("cb:file_open");
        r.s(name).ret().u(result);
        if (result != 0 && fileHandle != nullptr)
        {
            char label[24];
            std::snprintf(label, sizeof(label), "F%u", *fileHandle);
            r.out("handle").text(label);
        }
        return result;
    }
    void MILESCALL cbFileClose(uint32_t fileHandle)
    {
        const MilesFileCloseCallback client = clientFileClose();
        if (client) client(fileHandle);
        char label[24];
        std::snprintf(label, sizeof(label), "F%u", fileHandle);
        Rec r("cb:file_close");
        r.text(label);
    }
    int32_t MILESCALL cbFileSeek(uint32_t fileHandle, int32_t offset, uint32_t type)
    {
        const MilesFileSeekCallback client = clientFileSeek();
        const int32_t result = client ? client(fileHandle, offset, type) : 0;
        char label[24];
        std::snprintf(label, sizeof(label), "F%u", fileHandle);
        Rec r("cb:file_seek");
        r.text(label).i(offset).u(type).ret().i(result);
        return result;
    }
    uint32_t MILESCALL cbFileRead(uint32_t fileHandle, void *buffer, uint32_t bytes)
    {
        const MilesFileReadCallback client = clientFileRead();
        const uint32_t result = client ? client(fileHandle, buffer, bytes) : 0;
        char label[24];
        std::snprintf(label, sizeof(label), "F%u", fileHandle);
        Rec r("cb:file_read");
        r.text(label).u(bytes).ret().u(result);
        return result;
    }

    // ---- the 80 recording entries --------------------------------------------------------------------------------------------
#define ENTER(fn) CallScope scope_(#fn)
    // driver / system
    void MILESCALL t_startup()
    {
        {
            ENTER(AIL_startup);
            s_inner->AIL_startup();
        }
        Rec r("AIL_startup");
    }
    void MILESCALL t_shutdown()
    {
        {
            ENTER(AIL_shutdown);
            s_inner->AIL_shutdown();
        }
        Rec r("AIL_shutdown");
    }
    const char *MILESCALL t_last_error()
    {
        const char *result;
        {
            ENTER(AIL_last_error);
            result = s_inner->AIL_last_error();
        }
        Rec r("AIL_last_error");
        r.ret().s(result);
        return result;
    }
    const char *MILESCALL t_set_redist_directory(const char *dir)
    {
        const char *result;
        {
            ENTER(AIL_set_redist_directory);
            result = s_inner->AIL_set_redist_directory(dir);
        }
        Rec r("AIL_set_redist_directory");
        r.s(dir).ret().s(result);
        return result;
    }
    int32_t MILESCALL t_get_preference(uint32_t index)
    {
        int32_t result;
        {
            ENTER(AIL_get_preference);
            result = s_inner->AIL_get_preference(index);
        }
        Rec r("AIL_get_preference");
        r.u(index).ret().i(result);
        return result;
    }
    int32_t MILESCALL t_set_preference(uint32_t index, int32_t value)
    {
        int32_t result;
        {
            ENTER(AIL_set_preference);
            result = s_inner->AIL_set_preference(index, value);
        }
        Rec r("AIL_set_preference");
        r.u(index).i(value).ret().i(result);
        return result;
    }
    void MILESCALL t_lock()
    {
        {
            ENTER(AIL_lock);
            s_inner->AIL_lock();
        }
        Rec r("AIL_lock");
    }
    void MILESCALL t_unlock()
    {
        {
            ENTER(AIL_unlock);
            s_inner->AIL_unlock();
        }
        Rec r("AIL_unlock");
    }
    void MILESCALL t_serve()
    {
        {
            ENTER(AIL_serve);
            s_inner->AIL_serve();
        }
        Rec r("AIL_serve");
    }
    int32_t MILESCALL t_get_timer_highest_delay()
    {
        int32_t result;
        {
            ENTER(AIL_get_timer_highest_delay);
            result = s_inner->AIL_get_timer_highest_delay();
        }
        Rec r("AIL_get_timer_highest_delay");
        r.ret().i(result);
        return result;
    }
    void MILESCALL t_set_file_callbacks(MilesFileOpenCallback o, MilesFileCloseCallback c, MilesFileSeekCallback s, MilesFileReadCallback rd)
    {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_fileOpen = o;
            s_fileClose = c;
            s_fileSeek = s;
            s_fileRead = rd;
        }
        {
            ENTER(AIL_set_file_callbacks);
            s_inner->AIL_set_file_callbacks(o ? &cbFileOpen : nullptr, c ? &cbFileClose : nullptr, s ? &cbFileSeek : nullptr, rd ? &cbFileRead : nullptr);
        }
        Rec r("AIL_set_file_callbacks");
        r.cb(reinterpret_cast<const void *>(o)).cb(reinterpret_cast<const void *>(c)).cb(reinterpret_cast<const void *>(s)).cb(reinterpret_cast<const void *>(rd));
    }
    int32_t MILESCALL t_file_type(const void *data, uint32_t size)
    {
        int32_t result;
        {
            ENTER(AIL_file_type);
            result = s_inner->AIL_file_type(data, size);
        }
        Rec r("AIL_file_type");
        r.image(data, size).u(size).ret().i(result);
        return result;
    }
    int32_t MILESCALL t_WAV_info(const void *data, MilesSoundInfo *info)
    {
        int32_t result;
        {
            ENTER(AIL_WAV_info);
            result = s_inner->AIL_WAV_info(data, info);
        }
        Rec r("AIL_WAV_info");
        r.image(data, -1).ret().i(result);
        if (result != 0 && info != nullptr)
        {
            r.out("format").i(info->format).out("rate").u(info->rate).out("bits").i(info->bits).out("channels").i(info->channels)
             .out("samples").u(info->samples).out("data_len").u(info->data_len).out("block_size").u(info->block_size);
        }
        return result;
    }
    HDIGDRIVER MILESCALL t_open_digital_driver(uint32_t rate, int32_t bits, int32_t channels, uint32_t flags)
    {
        HDIGDRIVER result;
        {
            ENTER(AIL_open_digital_driver);
            result = s_inner->AIL_open_digital_driver(rate, bits, channels, flags);
        }
        Rec r("AIL_open_digital_driver");
        r.u(rate).i(bits).i(channels).x(flags).ret().text(r ? newLabel(result, K_driver) : std::string());
        return result;
    }
    void MILESCALL t_close_digital_driver(HDIGDRIVER d)
    {
        {
            ENTER(AIL_close_digital_driver);
            s_inner->AIL_close_digital_driver(d);
        }
        Rec r("AIL_close_digital_driver");
        r.h(d);
        if (r) forget(d);
    }
    int32_t MILESCALL t_digital_CPU_percent(HDIGDRIVER d)
    {
        int32_t result;
        {
            ENTER(AIL_digital_CPU_percent);
            result = s_inner->AIL_digital_CPU_percent(d);
        }
        Rec r("AIL_digital_CPU_percent");
        r.h(d).ret().i(result);
        return result;
    }
    int32_t MILESCALL t_digital_latency(HDIGDRIVER d)
    {
        int32_t result;
        {
            ENTER(AIL_digital_latency);
            result = s_inner->AIL_digital_latency(d);
        }
        Rec r("AIL_digital_latency");
        r.h(d).ret().i(result);
        return result;
    }
    // 3D providers / listener
    int32_t MILESCALL t_enumerate_3D_providers(HPROENUM *next, HPROVIDER *dest, char **name)
    {
        const HPROENUM before = next ? *next : 0;
        int32_t result;
        {
            ENTER(AIL_enumerate_3D_providers);
            result = s_inner->AIL_enumerate_3D_providers(next, dest, name);
        }
        Rec r("AIL_enumerate_3D_providers");
        r.u(before).ret().i(result);
        if (r && result != 0)
        {
            r.out("next").u(next ? *next : 0).out("dest").text(dest ? providerLabel(*dest) : std::string("null")).out("name").s(name ? *name : nullptr);
        }
        return result;
    }
    int32_t MILESCALL t_open_3D_provider(HPROVIDER p)
    {
        int32_t result;
        {
            ENTER(AIL_open_3D_provider);
            result = s_inner->AIL_open_3D_provider(p);
        }
        Rec r("AIL_open_3D_provider");
        r.h(p).ret().i(result);
        return result;
    }
    void MILESCALL t_close_3D_provider(HPROVIDER p)
    {
        {
            ENTER(AIL_close_3D_provider);
            s_inner->AIL_close_3D_provider(p);
        }
        Rec r("AIL_close_3D_provider");
        r.h(p);
    }
    H3DPOBJECT MILESCALL t_open_3D_listener(HPROVIDER p)
    {
        H3DPOBJECT result;
        {
            ENTER(AIL_open_3D_listener);
            result = s_inner->AIL_open_3D_listener(p);
        }
        Rec r("AIL_open_3D_listener");
        r.h(p).ret().text(r ? newLabel(result, K_listener) : std::string());
        return result;
    }
    void MILESCALL t_close_3D_listener(H3DPOBJECT l)
    {
        {
            ENTER(AIL_close_3D_listener);
            s_inner->AIL_close_3D_listener(l);
        }
        Rec r("AIL_close_3D_listener");
        r.h(l);
        if (r) forget(l);
    }
    void MILESCALL t_set_3D_position(H3DPOBJECT o, float x, float y, float z)
    {
        {
            ENTER(AIL_set_3D_position);
            s_inner->AIL_set_3D_position(o, x, y, z);
        }
        Rec r("AIL_set_3D_position");
        r.h(o).f(x).f(y).f(z);
    }
    void MILESCALL t_set_3D_velocity_vector(H3DPOBJECT o, float x, float y, float z)
    {
        {
            ENTER(AIL_set_3D_velocity_vector);
            s_inner->AIL_set_3D_velocity_vector(o, x, y, z);
        }
        Rec r("AIL_set_3D_velocity_vector");
        r.h(o).f(x).f(y).f(z);
    }
    void MILESCALL t_set_3D_orientation(H3DPOBJECT o, float fx, float fy, float fz, float ux, float uy, float uz)
    {
        {
            ENTER(AIL_set_3D_orientation);
            s_inner->AIL_set_3D_orientation(o, fx, fy, fz, ux, uy, uz);
        }
        Rec r("AIL_set_3D_orientation");
        r.h(o).f(fx).f(fy).f(fz).f(ux).f(uy).f(uz);
    }
    void MILESCALL t_set_3D_rolloff_factor(HPROVIDER p, float factor)
    {
        {
            ENTER(AIL_set_3D_rolloff_factor);
            s_inner->AIL_set_3D_rolloff_factor(p, factor);
        }
        Rec r("AIL_set_3D_rolloff_factor");
        r.h(p).f(factor);
    }
    void MILESCALL t_set_3D_room_type(HPROVIDER p, int32_t type)
    {
        {
            ENTER(AIL_set_3D_room_type);
            s_inner->AIL_set_3D_room_type(p, type);
        }
        Rec r("AIL_set_3D_room_type");
        r.h(p).i(type);
    }
    int32_t MILESCALL t_3D_room_type(HPROVIDER p)
    {
        int32_t result;
        {
            ENTER(AIL_3D_room_type);
            result = s_inner->AIL_3D_room_type(p);
        }
        Rec r("AIL_3D_room_type");
        r.h(p).ret().i(result);
        return result;
    }
    // 2D samples
    HSAMPLE MILESCALL t_allocate_sample_handle(HDIGDRIVER d)
    {
        HSAMPLE result;
        {
            ENTER(AIL_allocate_sample_handle);
            result = s_inner->AIL_allocate_sample_handle(d);
        }
        Rec r("AIL_allocate_sample_handle");
        r.h(d).ret().text(r ? newLabel(result, K_sample) : std::string());
        return result;
    }
    void MILESCALL t_init_sample(HSAMPLE s)
    {
        {
            ENTER(AIL_init_sample);
            s_inner->AIL_init_sample(s);
        }
        Rec r("AIL_init_sample");
        r.h(s);
    }
    void MILESCALL t_release_sample_handle(HSAMPLE s)
    {
        {
            ENTER(AIL_release_sample_handle);
            s_inner->AIL_release_sample_handle(s);
        }
        Rec r("AIL_release_sample_handle");
        r.h(s);
        if (r) forget(s);
    }
    int32_t MILESCALL t_set_named_sample_file(HSAMPLE s, const char *ext, const void *data, uint32_t size, int32_t offset)
    {
        int32_t result;
        {
            ENTER(AIL_set_named_sample_file);
            result = s_inner->AIL_set_named_sample_file(s, ext, data, size, offset);
        }
        Rec r("AIL_set_named_sample_file");
        r.h(s).s(ext).image(data, size).u(size).i(offset).ret().i(result);
        return result;
    }
    void MILESCALL t_start_sample(HSAMPLE s)
    {
        {
            ENTER(AIL_start_sample);
            s_inner->AIL_start_sample(s);
        }
        Rec r("AIL_start_sample");
        r.h(s);
    }
    void MILESCALL t_stop_sample(HSAMPLE s)
    {
        {
            ENTER(AIL_stop_sample);
            s_inner->AIL_stop_sample(s);
        }
        Rec r("AIL_stop_sample");
        r.h(s);
    }
    void MILESCALL t_end_sample(HSAMPLE s)
    {
        {
            ENTER(AIL_end_sample);
            s_inner->AIL_end_sample(s);
        }
        Rec r("AIL_end_sample");
        r.h(s);
    }
    uint32_t MILESCALL t_sample_status(HSAMPLE s)
    {
        uint32_t result;
        {
            ENTER(AIL_sample_status);
            result = s_inner->AIL_sample_status(s);
        }
        Rec r("AIL_sample_status");
        r.h(s).ret().u(result);
        return result;
    }
    void MILESCALL t_set_sample_loop_count(HSAMPLE s, int32_t count)
    {
        {
            ENTER(AIL_set_sample_loop_count);
            s_inner->AIL_set_sample_loop_count(s, count);
        }
        Rec r("AIL_set_sample_loop_count");
        r.h(s).i(count);
    }
    void MILESCALL t_set_sample_loop_block(HSAMPLE s, int32_t start, int32_t end)
    {
        {
            ENTER(AIL_set_sample_loop_block);
            s_inner->AIL_set_sample_loop_block(s, start, end);
        }
        Rec r("AIL_set_sample_loop_block");
        r.h(s).i(start).i(end);
    }
    void MILESCALL t_register_EOS_callback(HSAMPLE s, MilesSampleCallback cb)
    {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_eos2d[s] = cb;
        }
        {
            ENTER(AIL_register_EOS_callback);
            s_inner->AIL_register_EOS_callback(s, cb ? &cbEos2d : nullptr);
        }
        Rec r("AIL_register_EOS_callback");
        r.h(s).cb(reinterpret_cast<const void *>(cb));
    }
    void MILESCALL t_set_sample_volume_levels(HSAMPLE s, float left, float right)
    {
        {
            ENTER(AIL_set_sample_volume_levels);
            s_inner->AIL_set_sample_volume_levels(s, left, right);
        }
        Rec r("AIL_set_sample_volume_levels");
        r.h(s).f(left).f(right);
    }
    void MILESCALL t_sample_volume_levels(HSAMPLE s, float *left, float *right)
    {
        {
            ENTER(AIL_sample_volume_levels);
            s_inner->AIL_sample_volume_levels(s, left, right);
        }
        Rec r("AIL_sample_volume_levels");
        r.h(s);
        if (left) r.out("left").f(*left);
        if (right) r.out("right").f(*right);
    }
    void MILESCALL t_set_sample_reverb_levels(HSAMPLE s, float dry, float wet)
    {
        {
            ENTER(AIL_set_sample_reverb_levels);
            s_inner->AIL_set_sample_reverb_levels(s, dry, wet);
        }
        Rec r("AIL_set_sample_reverb_levels");
        r.h(s).f(dry).f(wet);
    }
    void MILESCALL t_set_sample_playback_rate(HSAMPLE s, int32_t rate)
    {
        {
            ENTER(AIL_set_sample_playback_rate);
            s_inner->AIL_set_sample_playback_rate(s, rate);
        }
        Rec r("AIL_set_sample_playback_rate");
        r.h(s).i(rate);
    }
    int32_t MILESCALL t_sample_playback_rate(HSAMPLE s)
    {
        int32_t result;
        {
            ENTER(AIL_sample_playback_rate);
            result = s_inner->AIL_sample_playback_rate(s);
        }
        Rec r("AIL_sample_playback_rate");
        r.h(s).ret().i(result);
        return result;
    }
    void MILESCALL t_sample_ms_position(HSAMPLE s, int32_t *total, int32_t *current)
    {
        {
            ENTER(AIL_sample_ms_position);
            s_inner->AIL_sample_ms_position(s, total, current);
        }
        Rec r("AIL_sample_ms_position");
        r.h(s);
        if (total) r.out("total").i(*total);
        if (current) r.out("current").i(*current);
    }
    void MILESCALL t_set_sample_ms_position(HSAMPLE s, int32_t ms)
    {
        {
            ENTER(AIL_set_sample_ms_position);
            s_inner->AIL_set_sample_ms_position(s, ms);
        }
        Rec r("AIL_set_sample_ms_position");
        r.h(s).i(ms);
    }
    // 3D samples
    H3DSAMPLE MILESCALL t_allocate_3D_sample_handle(HPROVIDER p)
    {
        H3DSAMPLE result;
        {
            ENTER(AIL_allocate_3D_sample_handle);
            result = s_inner->AIL_allocate_3D_sample_handle(p);
        }
        Rec r("AIL_allocate_3D_sample_handle");
        r.h(p).ret().text(r ? newLabel(result, K_sample3d) : std::string());
        return result;
    }
    void MILESCALL t_release_3D_sample_handle(H3DSAMPLE s)
    {
        {
            ENTER(AIL_release_3D_sample_handle);
            s_inner->AIL_release_3D_sample_handle(s);
        }
        Rec r("AIL_release_3D_sample_handle");
        r.h(s);
        if (r) forget(s);
    }
    int32_t MILESCALL t_set_3D_sample_file(H3DSAMPLE s, const void *file)
    {
        int32_t result;
        {
            ENTER(AIL_set_3D_sample_file);
            result = s_inner->AIL_set_3D_sample_file(s, file);
        }
        Rec r("AIL_set_3D_sample_file");
        r.h(s).image(file, -1).ret().i(result);
        return result;
    }
    void MILESCALL t_start_3D_sample(H3DSAMPLE s)
    {
        {
            ENTER(AIL_start_3D_sample);
            s_inner->AIL_start_3D_sample(s);
        }
        Rec r("AIL_start_3D_sample");
        r.h(s);
    }
    void MILESCALL t_stop_3D_sample(H3DSAMPLE s)
    {
        {
            ENTER(AIL_stop_3D_sample);
            s_inner->AIL_stop_3D_sample(s);
        }
        Rec r("AIL_stop_3D_sample");
        r.h(s);
    }
    void MILESCALL t_end_3D_sample(H3DSAMPLE s)
    {
        {
            ENTER(AIL_end_3D_sample);
            s_inner->AIL_end_3D_sample(s);
        }
        Rec r("AIL_end_3D_sample");
        r.h(s);
    }
    uint32_t MILESCALL t_3D_sample_status(H3DSAMPLE s)
    {
        uint32_t result;
        {
            ENTER(AIL_3D_sample_status);
            result = s_inner->AIL_3D_sample_status(s);
        }
        Rec r("AIL_3D_sample_status");
        r.h(s).ret().u(result);
        return result;
    }
    void MILESCALL t_set_3D_sample_loop_count(H3DSAMPLE s, int32_t count)
    {
        {
            ENTER(AIL_set_3D_sample_loop_count);
            s_inner->AIL_set_3D_sample_loop_count(s, count);
        }
        Rec r("AIL_set_3D_sample_loop_count");
        r.h(s).i(count);
    }
    void MILESCALL t_register_3D_EOS_callback(H3DSAMPLE s, Miles3DSampleCallback cb)
    {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_eos3d[s] = cb;
        }
        {
            ENTER(AIL_register_3D_EOS_callback);
            s_inner->AIL_register_3D_EOS_callback(s, cb ? &cbEos3d : nullptr);
        }
        Rec r("AIL_register_3D_EOS_callback");
        r.h(s).cb(reinterpret_cast<const void *>(cb));
    }
    void MILESCALL t_set_3D_sample_volume(H3DSAMPLE s, float volume)
    {
        {
            ENTER(AIL_set_3D_sample_volume);
            s_inner->AIL_set_3D_sample_volume(s, volume);
        }
        Rec r("AIL_set_3D_sample_volume");
        r.h(s).f(volume);
    }
    float MILESCALL t_3D_sample_volume(H3DSAMPLE s)
    {
        float result;
        {
            ENTER(AIL_3D_sample_volume);
            result = s_inner->AIL_3D_sample_volume(s);
        }
        Rec r("AIL_3D_sample_volume");
        r.h(s).ret().f(result);
        return result;
    }
    void MILESCALL t_set_3D_sample_playback_rate(H3DSAMPLE s, int32_t rate)
    {
        {
            ENTER(AIL_set_3D_sample_playback_rate);
            s_inner->AIL_set_3D_sample_playback_rate(s, rate);
        }
        Rec r("AIL_set_3D_sample_playback_rate");
        r.h(s).i(rate);
    }
    int32_t MILESCALL t_3D_sample_playback_rate(H3DSAMPLE s)
    {
        int32_t result;
        {
            ENTER(AIL_3D_sample_playback_rate);
            result = s_inner->AIL_3D_sample_playback_rate(s);
        }
        Rec r("AIL_3D_sample_playback_rate");
        r.h(s).ret().i(result);
        return result;
    }
    void MILESCALL t_set_3D_sample_offset(H3DSAMPLE s, uint32_t offset)
    {
        {
            ENTER(AIL_set_3D_sample_offset);
            s_inner->AIL_set_3D_sample_offset(s, offset);
        }
        Rec r("AIL_set_3D_sample_offset");
        r.h(s).u(offset);
    }
    int32_t MILESCALL t_3D_sample_offset(H3DSAMPLE s)
    {
        int32_t result;
        {
            ENTER(AIL_3D_sample_offset);
            result = s_inner->AIL_3D_sample_offset(s);
        }
        Rec r("AIL_3D_sample_offset");
        r.h(s).ret().i(result);
        return result;
    }
    void MILESCALL t_set_3D_sample_distances(H3DSAMPLE s, float maxDist, float minDist)
    {
        {
            ENTER(AIL_set_3D_sample_distances);
            s_inner->AIL_set_3D_sample_distances(s, maxDist, minDist);
        }
        Rec r("AIL_set_3D_sample_distances");
        r.h(s).f(maxDist).f(minDist);
    }
    void MILESCALL t_set_3D_sample_effects_level(H3DSAMPLE s, float level)
    {
        {
            ENTER(AIL_set_3D_sample_effects_level);
            s_inner->AIL_set_3D_sample_effects_level(s, level);
        }
        Rec r("AIL_set_3D_sample_effects_level");
        r.h(s).f(level);
    }
    float MILESCALL t_3D_sample_effects_level(H3DSAMPLE s)
    {
        float result;
        {
            ENTER(AIL_3D_sample_effects_level);
            result = s_inner->AIL_3D_sample_effects_level(s);
        }
        Rec r("AIL_3D_sample_effects_level");
        r.h(s).ret().f(result);
        return result;
    }
    void MILESCALL t_set_3D_sample_occlusion(H3DSAMPLE s, float occlusion)
    {
        {
            ENTER(AIL_set_3D_sample_occlusion);
            s_inner->AIL_set_3D_sample_occlusion(s, occlusion);
        }
        Rec r("AIL_set_3D_sample_occlusion");
        r.h(s).f(occlusion);
    }
    void MILESCALL t_set_3D_sample_obstruction(H3DSAMPLE s, float obstruction)
    {
        {
            ENTER(AIL_set_3D_sample_obstruction);
            s_inner->AIL_set_3D_sample_obstruction(s, obstruction);
        }
        Rec r("AIL_set_3D_sample_obstruction");
        r.h(s).f(obstruction);
    }
    // streams
    HSTREAM MILESCALL t_open_stream(HDIGDRIVER d, const char *name, int32_t streamMem)
    {
        HSTREAM result;
        {
            ENTER(AIL_open_stream);
            result = s_inner->AIL_open_stream(d, name, streamMem);
        }
        Rec r("AIL_open_stream");
        r.h(d).s(name).i(streamMem).ret().text(r ? newLabel(result, K_stream) : std::string());
        return result;
    }
    void MILESCALL t_close_stream(HSTREAM s)
    {
        {
            ENTER(AIL_close_stream);
            s_inner->AIL_close_stream(s);
        }
        Rec r("AIL_close_stream");
        r.h(s);
        if (r) forget(s);
    }
    void MILESCALL t_start_stream(HSTREAM s)
    {
        {
            ENTER(AIL_start_stream);
            s_inner->AIL_start_stream(s);
        }
        Rec r("AIL_start_stream");
        r.h(s);
    }
    uint32_t MILESCALL t_stream_status(HSTREAM s)
    {
        uint32_t result;
        {
            ENTER(AIL_stream_status);
            result = s_inner->AIL_stream_status(s);
        }
        Rec r("AIL_stream_status");
        r.h(s).ret().u(result);
        return result;
    }
    void MILESCALL t_set_stream_loop_count(HSTREAM s, int32_t count)
    {
        {
            ENTER(AIL_set_stream_loop_count);
            s_inner->AIL_set_stream_loop_count(s, count);
        }
        Rec r("AIL_set_stream_loop_count");
        r.h(s).i(count);
    }
    void MILESCALL t_set_stream_loop_block(HSTREAM s, int32_t start, int32_t end)
    {
        {
            ENTER(AIL_set_stream_loop_block);
            s_inner->AIL_set_stream_loop_block(s, start, end);
        }
        Rec r("AIL_set_stream_loop_block");
        r.h(s).i(start).i(end);
    }
    void MILESCALL t_register_stream_callback(HSTREAM s, MilesStreamCallback cb)
    {
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_eosStream[s] = cb;
        }
        {
            ENTER(AIL_register_stream_callback);
            s_inner->AIL_register_stream_callback(s, cb ? &cbEosStream : nullptr);
        }
        Rec r("AIL_register_stream_callback");
        r.h(s).cb(reinterpret_cast<const void *>(cb));
    }
    void MILESCALL t_set_stream_volume_levels(HSTREAM s, float left, float right)
    {
        {
            ENTER(AIL_set_stream_volume_levels);
            s_inner->AIL_set_stream_volume_levels(s, left, right);
        }
        Rec r("AIL_set_stream_volume_levels");
        r.h(s).f(left).f(right);
    }
    void MILESCALL t_stream_volume_levels(HSTREAM s, float *left, float *right)
    {
        {
            ENTER(AIL_stream_volume_levels);
            s_inner->AIL_stream_volume_levels(s, left, right);
        }
        Rec r("AIL_stream_volume_levels");
        r.h(s);
        if (left) r.out("left").f(*left);
        if (right) r.out("right").f(*right);
    }
    void MILESCALL t_set_stream_reverb_levels(HSTREAM s, float dry, float wet)
    {
        {
            ENTER(AIL_set_stream_reverb_levels);
            s_inner->AIL_set_stream_reverb_levels(s, dry, wet);
        }
        Rec r("AIL_set_stream_reverb_levels");
        r.h(s).f(dry).f(wet);
    }
    void MILESCALL t_set_stream_playback_rate(HSTREAM s, int32_t rate)
    {
        {
            ENTER(AIL_set_stream_playback_rate);
            s_inner->AIL_set_stream_playback_rate(s, rate);
        }
        Rec r("AIL_set_stream_playback_rate");
        r.h(s).i(rate);
    }
    int32_t MILESCALL t_stream_playback_rate(HSTREAM s)
    {
        int32_t result;
        {
            ENTER(AIL_stream_playback_rate);
            result = s_inner->AIL_stream_playback_rate(s);
        }
        Rec r("AIL_stream_playback_rate");
        r.h(s).ret().i(result);
        return result;
    }
    void MILESCALL t_stream_ms_position(HSTREAM s, int32_t *total, int32_t *current)
    {
        {
            ENTER(AIL_stream_ms_position);
            s_inner->AIL_stream_ms_position(s, total, current);
        }
        Rec r("AIL_stream_ms_position");
        r.h(s);
        if (total) r.out("total").i(*total);
        if (current) r.out("current").i(*current);
    }
    void MILESCALL t_set_stream_ms_position(HSTREAM s, int32_t ms)
    {
        {
            ENTER(AIL_set_stream_ms_position);
            s_inner->AIL_set_stream_ms_position(s, ms);
        }
        Rec r("AIL_set_stream_ms_position");
        r.h(s).i(ms);
    }
#undef ENTER

    void buildTable()
    {
        if (s_tableBuilt)
            return;
        s_tableBuilt = true;
        MilesApi &t = s_table;
        t.AIL_startup = &t_startup;
        t.AIL_shutdown = &t_shutdown;
        t.AIL_last_error = &t_last_error;
        t.AIL_set_redist_directory = &t_set_redist_directory;
        t.AIL_get_preference = &t_get_preference;
        t.AIL_set_preference = &t_set_preference;
        t.AIL_lock = &t_lock;
        t.AIL_unlock = &t_unlock;
        t.AIL_serve = &t_serve;
        t.AIL_get_timer_highest_delay = &t_get_timer_highest_delay;
        t.AIL_set_file_callbacks = &t_set_file_callbacks;
        t.AIL_file_type = &t_file_type;
        t.AIL_WAV_info = &t_WAV_info;
        t.AIL_open_digital_driver = &t_open_digital_driver;
        t.AIL_close_digital_driver = &t_close_digital_driver;
        t.AIL_digital_CPU_percent = &t_digital_CPU_percent;
        t.AIL_digital_latency = &t_digital_latency;
        t.AIL_enumerate_3D_providers = &t_enumerate_3D_providers;
        t.AIL_open_3D_provider = &t_open_3D_provider;
        t.AIL_close_3D_provider = &t_close_3D_provider;
        t.AIL_open_3D_listener = &t_open_3D_listener;
        t.AIL_close_3D_listener = &t_close_3D_listener;
        t.AIL_set_3D_position = &t_set_3D_position;
        t.AIL_set_3D_velocity_vector = &t_set_3D_velocity_vector;
        t.AIL_set_3D_orientation = &t_set_3D_orientation;
        t.AIL_set_3D_rolloff_factor = &t_set_3D_rolloff_factor;
        t.AIL_set_3D_room_type = &t_set_3D_room_type;
        t.AIL_3D_room_type = &t_3D_room_type;
        t.AIL_allocate_sample_handle = &t_allocate_sample_handle;
        t.AIL_init_sample = &t_init_sample;
        t.AIL_release_sample_handle = &t_release_sample_handle;
        t.AIL_set_named_sample_file = &t_set_named_sample_file;
        t.AIL_start_sample = &t_start_sample;
        t.AIL_stop_sample = &t_stop_sample;
        t.AIL_end_sample = &t_end_sample;
        t.AIL_sample_status = &t_sample_status;
        t.AIL_set_sample_loop_count = &t_set_sample_loop_count;
        t.AIL_set_sample_loop_block = &t_set_sample_loop_block;
        t.AIL_register_EOS_callback = &t_register_EOS_callback;
        t.AIL_set_sample_volume_levels = &t_set_sample_volume_levels;
        t.AIL_sample_volume_levels = &t_sample_volume_levels;
        t.AIL_set_sample_reverb_levels = &t_set_sample_reverb_levels;
        t.AIL_set_sample_playback_rate = &t_set_sample_playback_rate;
        t.AIL_sample_playback_rate = &t_sample_playback_rate;
        t.AIL_sample_ms_position = &t_sample_ms_position;
        t.AIL_set_sample_ms_position = &t_set_sample_ms_position;
        t.AIL_allocate_3D_sample_handle = &t_allocate_3D_sample_handle;
        t.AIL_release_3D_sample_handle = &t_release_3D_sample_handle;
        t.AIL_set_3D_sample_file = &t_set_3D_sample_file;
        t.AIL_start_3D_sample = &t_start_3D_sample;
        t.AIL_stop_3D_sample = &t_stop_3D_sample;
        t.AIL_end_3D_sample = &t_end_3D_sample;
        t.AIL_3D_sample_status = &t_3D_sample_status;
        t.AIL_set_3D_sample_loop_count = &t_set_3D_sample_loop_count;
        t.AIL_register_3D_EOS_callback = &t_register_3D_EOS_callback;
        t.AIL_set_3D_sample_volume = &t_set_3D_sample_volume;
        t.AIL_3D_sample_volume = &t_3D_sample_volume;
        t.AIL_set_3D_sample_playback_rate = &t_set_3D_sample_playback_rate;
        t.AIL_3D_sample_playback_rate = &t_3D_sample_playback_rate;
        t.AIL_set_3D_sample_offset = &t_set_3D_sample_offset;
        t.AIL_3D_sample_offset = &t_3D_sample_offset;
        t.AIL_set_3D_sample_distances = &t_set_3D_sample_distances;
        t.AIL_set_3D_sample_effects_level = &t_set_3D_sample_effects_level;
        t.AIL_3D_sample_effects_level = &t_3D_sample_effects_level;
        t.AIL_set_3D_sample_occlusion = &t_set_3D_sample_occlusion;
        t.AIL_set_3D_sample_obstruction = &t_set_3D_sample_obstruction;
        t.AIL_open_stream = &t_open_stream;
        t.AIL_close_stream = &t_close_stream;
        t.AIL_start_stream = &t_start_stream;
        t.AIL_stream_status = &t_stream_status;
        t.AIL_set_stream_loop_count = &t_set_stream_loop_count;
        t.AIL_set_stream_loop_block = &t_set_stream_loop_block;
        t.AIL_register_stream_callback = &t_register_stream_callback;
        t.AIL_set_stream_volume_levels = &t_set_stream_volume_levels;
        t.AIL_stream_volume_levels = &t_stream_volume_levels;
        t.AIL_set_stream_reverb_levels = &t_set_stream_reverb_levels;
        t.AIL_set_stream_playback_rate = &t_set_stream_playback_rate;
        t.AIL_stream_playback_rate = &t_stream_playback_rate;
        t.AIL_stream_ms_position = &t_stream_ms_position;
        t.AIL_set_stream_ms_position = &t_set_stream_ms_position;
    }

    std::string expandPath(const char *path)
    {
        std::string out;
        for (const char *p = path; *p != '\0'; ++p)
        {
            if (p[0] == '%' && p[1] == 'p')
            {
                char pid[16];
                std::snprintf(pid, sizeof(pid), "%lu", static_cast<unsigned long>(GetCurrentProcessId()));
                out += pid;
                ++p;
            }
            else
                out += *p;
        }
        return out;
    }

    void closeLocked();
    bool s_atExitRegistered = false;
    // the client never unbinds Miles (its exit chain only runs Audio::remove): the trace is completed when the process exits
    void atExitEnd()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        closeLocked();
    }

    void closeLocked()
    {
        if (s_file == nullptr)
            return;
        for (std::map<std::string, uint64_t>::const_iterator it = s_counts.begin(); it != s_counts.end(); ++it)
            std::fprintf(s_file, "# count %s %llu\n", it->first.c_str(), static_cast<unsigned long long>(it->second));
        std::fprintf(s_file, "# end lines=%llu\n", static_cast<unsigned long long>(s_lines));
        std::fclose(s_file);
        s_file = nullptr;
    }
}

const char *MilesTrace::environmentVariable() { return "SWG_MILES_TRACE"; }

const MilesApi *MilesTrace::begin(const MilesApi *innerTable, const char *path)
{
    end();
    if (innerTable == nullptr || path == nullptr || *path == '\0')
        return nullptr;
    const std::string name = expandPath(path);
    FILE *file = std::fopen(name.c_str(), "wb");
    if (file == nullptr)
        return nullptr;
    std::lock_guard<std::mutex> lock(s_mutex);
    buildTable();
    s_fileBuffer.assign(1 << 20, '\0');
    std::setvbuf(file, s_fileBuffer.data(), _IOFBF, s_fileBuffer.size());
    s_inner = innerTable;
    s_lines = 0;
    s_start = std::chrono::steady_clock::now();
    s_lastFlush = s_start;
    s_mainThread = GetCurrentThreadId();
    s_threads.clear();
    s_labels.clear();
    for (int i = 0; i < 6; ++i) s_next[i] = 0;
    s_counts.clear();
    s_eos2d.clear();
    s_eos3d.clear();
    s_eosStream.clear();
    s_fileOpen = nullptr;
    s_fileClose = nullptr;
    s_fileSeek = nullptr;
    s_fileRead = nullptr;
    std::fprintf(file, "# SWG Miles trace 1 (src/client/audio/MilesTrace.h; columns: sequence, ms, thread, call)\n");
    std::fprintf(file, "# pid %lu\n", static_cast<unsigned long>(GetCurrentProcessId()));
    s_file = file;
    if (!s_atExitRegistered)
    {
        s_atExitRegistered = true;
        std::atexit(&atExitEnd);
    }
    return &s_table;
}

void MilesTrace::end()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    closeLocked();
}

bool MilesTrace::isActive()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_file != nullptr;
}

const MilesApi *MilesTrace::table() { return s_tableBuilt ? &s_table : nullptr; }
const MilesApi *MilesTrace::inner() { return s_inner; }

uint64_t MilesTrace::lineCount()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_lines;
}

void MilesTrace::flush()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_file != nullptr)
        std::fflush(s_file);
}
