// w22_final_texture_race_test.cpp -- the reference count of a named Texture while the asynchronous loader's worker thread pins it.
//
// Texture::release decrements the count without TextureList's critical section (`mov ecx, [esi]; dec ecx` .. `mov [esi], ecx`), then
// removes the texture from the list and deletes it; the asynchronous loader's worker pins every ".dds" of a request through
// TextureList::asynchronousLoaderFetchNoCreate -> create, which looks the texture up and increments its count (Texture::fetch)
// UNDER the section.  This is the pattern fixed in MeshGeneratorTemplate::release (the Debug crash in ~GroundScene).
// The two failures (in the original as well):
//   A  a lost update: the worker's locked increment and the main thread's unlocked decrement interleave and one is lost (the count ends one too low: freed under a
//      holder; or one too high: a leak);
//   B  a resurrection: release drops the count to 0 and, before removeFromList takes the section, the worker finds the texture and pins it; release then deletes it
//      and the worker's request holds a freed texture.
// The test runs the real TextureList / Texture code (the DDS loaded through the real Texture::load from a 1x1 ARGB_8888 file, the plugin's texture data a fake) with
// the worker-side function on a second thread against the main thread's fetch / release, and checks that no update is lost (A) and that no texture is destroyed with
// a reference counted (B).  It also checks the unnamed path (a texture in no list: an atomic decrement, deleted at the last release).
#include "GraphicsDiffSupport.h"

#include "CrcStrings.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace
{
    int s_failures = 0;
#define CHECK(cond, ...)                                                                                     \
    do                                                                                                       \
    {                                                                                                        \
        if (!(cond))                                                                                         \
        {                                                                                                    \
            ++s_failures;                                                                                    \
            std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond);                                    \
            std::printf(__VA_ARGS__);                                                                        \
            std::printf("\n");                                                                               \
            std::fflush(stdout);                                                                             \
        }                                                                                                    \
    } while (0)

    std::atomic<int> s_live(0);
    std::atomic<int> s_deletedWithReference(0);
    std::mutex s_deadLock;
    std::set<const void *> s_dead;                            // textures destroyed while a reference was still counted (never released again: a use after free)

    // the plugin's texture data: ~Texture deletes it while the texture's members are still alive, so its destructor sees the final count
    class RaceTextureData : public TextureGraphicsData
    {
    public:
        explicit RaceTextureData(const Texture &owner) : m_owner(&owner)
        {
            ++s_live;
            std::lock_guard<std::mutex> lock(s_deadLock);
            s_dead.erase(m_owner);                            // a new texture at the address of a dead one
        }
        ~RaceTextureData() override
        {
            if (m_owner->getReferenceCount() != 0)
            {
                ++s_deletedWithReference;
                std::lock_guard<std::mutex> lock(s_deadLock);
                s_dead.insert(m_owner);
            }
            --s_live;
        }
        TextureFormat getNativeFormat() const override { return TF_ARGB_8888; }
        void lock(LockData &lockData) override
        {
            m_pixels.assign(static_cast<size_t>(lockData.getWidth() > 0 ? lockData.getWidth() : 1) * static_cast<size_t>(lockData.getHeight() > 0 ? lockData.getHeight() : 1), 0u);
            lockData.setPitch((lockData.getWidth() > 0 ? lockData.getWidth() : 1) * 4);
            lockData.setPixelData(m_pixels.data());
        }
        void unlock(LockData &) override {}

    private:
        const Texture *m_owner;
        std::vector<uint32_t> m_pixels;
    };

    TextureGraphicsData *__cdecl createRaceTextureData(const Texture &texture, const TextureFormat *, int) { return new RaceTextureData(texture); }

    // a 1x1 ARGB_8888 DDS (DDPF_RGB | DDPF_ALPHAPIXELS = 0x41, 32 bits, the masks Texture::load's format decision accepts as TF_ARGB_8888)
    std::vector<uint8_t> makeDds()
    {
        std::vector<uint8_t> file(4 + 0x7c + 4, 0);
        const auto put = [&file](size_t offset, uint32_t value) { std::memcpy(&file[offset], &value, 4); };
        std::memcpy(&file[0], "DDS ", 4);
        put(4 + 0x00, 0x7c);
        put(4 + 0x04, 0x100f);
        put(4 + 0x08, 1);            // height
        put(4 + 0x0c, 1);            // width
        put(4 + 0x10, 4);
        put(4 + 0x18, 1);            // mip levels
        put(4 + 0x48, 0x20);
        put(4 + 0x4c, 0x41);
        put(4 + 0x54, 0x20);
        put(4 + 0x58, 0x00ff0000u);
        put(4 + 0x5c, 0x0000ff00u);
        put(4 + 0x60, 0x000000ffu);
        put(4 + 0x64, 0xff000000u);
        put(4 + 0x68, 0x1000);
        put(4 + 0x7c, 0xff336699u);  // the pixel
        return file;
    }
    std::vector<uint8_t> s_dds;
    std::atomic<int> s_opens(0);
    bool openDds(const char *fileName, std::vector<uint8_t> &data)
    {
        const size_t n = std::strlen(fileName);
        if (n < 4 || std::strcmp(fileName + n - 4, ".dds") != 0)
            return false;
        ++s_opens;
        data = s_dds;
        return true;
    }

    bool isDead(const void *p)
    {
        std::lock_guard<std::mutex> lock(s_deadLock);
        return s_dead.count(p) != 0;
    }

    // A: the worker pins the texture `pins` times (as the loader's worker does for every request naming it) while the main thread fetches and releases it without
    // end; the count must then be exactly the main thread's baseline reference plus the pins.
    void testLostUpdates(int run, int pins)
    {
        char fileName[64];
        std::snprintf(fileName, sizeof(fileName), "texture/w22_final_race_a%d.dds", run);           // a texture of its own per run
        const TemporaryCrcString name(fileName, true);
        const Texture *const baseline = TextureList::fetch(name);                                  // created and loaded, count 1
        CHECK(baseline != nullptr && baseline->getReferenceCount() == 1, "the texture was not created");
        if (!baseline)
            return;
        CHECK(baseline->getWidth() == 1 && baseline->getHeight() == 1 && baseline->getMipmapLevelCount() == 1, "the DDS was not loaded (%d x %d, %d levels)",
              baseline->getWidth(), baseline->getHeight(), baseline->getMipmapLevelCount());
        std::vector<const void *> held;
        held.reserve(static_cast<size_t>(pins));
        std::atomic<bool> done(false);
        std::thread worker([&]() {
            PerThreadData::threadInstall();                                                       // as the loader's thread does (Thread::threadFunc)
            for (int i = 0; i < pins; ++i)
                held.push_back(TextureList::asynchronousLoaderFetchNoCreate(fileName));          // on the worker thread
            done = true;
            PerThreadData::threadRemove();
        });
        long long mainPairs = 0;
        while (!done.load())
        {
            baseline->fetch();                                                                    // the callers' fetch of a texture they keep
            baseline->release();
            const Texture *const again = TextureList::fetch(name);
            again->release();
            ++mainPairs;
        }
        worker.join();
        int found = 0;
        for (size_t i = 0; i < held.size(); ++i)
            found += held[i] == baseline ? 1 : 0;
        const int count = baseline->getReferenceCount();
        std::printf("A: %d worker pins, %lld main thread fetch / release pairs meanwhile; count %d (expected %d)\n", found, mainPairs, count, 1 + found);
        std::fflush(stdout);
        CHECK(found == pins, "the worker found the texture %d times of %d", found, pins);
        CHECK(count == 1 + found, "lost updates: the count is %d, the holders are %d", count, 1 + found);
        if (count == 1 + found)
        {
            for (size_t i = 0; i < held.size(); ++i)
                if (held[i])
                    TextureList::asynchronousLoaderRelease(held[i]);                              // processCallbacks: on the main thread
            CHECK(baseline->getReferenceCount() == 1, "count after the worker's references went: %d", baseline->getReferenceCount());
            baseline->release();
            CHECK(TextureList::asynchronousLoaderFetchNoCreate(fileName) == nullptr, "the texture is still listed after its last release");
        }
        else
            std::printf("A: the texture is leaked on purpose (its count is wrong: releasing every holder would free it under a holder or never)\n");
    }

    // B: the main thread creates the texture and releases its only reference, over and over; the worker pins it whenever it finds it and hands its reference to the
    // main thread, which releases it (the loader's order).  No texture may be destroyed with a reference counted.
    void testResurrection(int rounds)
    {
        const char *const fileName = "texture/w22_final_race_b.dds";
        const TemporaryCrcString name(fileName, true);
        std::mutex queueLock;
        std::deque<const void *> handedOver;
        std::atomic<bool> done(false);
        std::atomic<long long> pins(0);
        std::thread worker([&]() {
            PerThreadData::threadInstall();
            while (!done.load())
            {
                {
                    // the hand-over is bounded, as the loader's request queue is: without the bound the worker's pins outrun the main thread's releases in a slow
                    // (Debug) build, and the queue grows until the address space is gone
                    std::unique_lock<std::mutex> lock(queueLock);
                    if (handedOver.size() >= 4096)
                    {
                        lock.unlock();
                        std::this_thread::yield();
                        continue;
                    }
                }
                if (const void *const p = TextureList::asynchronousLoaderFetchNoCreate(fileName))
                {
                    ++pins;
                    std::lock_guard<std::mutex> lock(queueLock);
                    handedOver.push_back(p);
                }
#if defined(_DEBUG)
                // (x64 Debug) the Debug runtime's mutex starves the main thread against this spinning worker (minutes instead of seconds); the yield keeps the race
                // not the starvation.  (W64E final) x86 Debug too: under load the starved main thread drains the hand-over queue so rarely that the worker's pins
                // (likely) exhaust the 32-bit Debug heap -- std::terminate, exit code 3 (seen in the integrated tree's Debug runs, alone as well).
                std::this_thread::yield();
#endif
            }
            PerThreadData::threadRemove();
        });
        int deadPins = 0;
        const auto drain = [&]() {
            std::deque<const void *> mine;
            {
                std::lock_guard<std::mutex> lock(queueLock);
                mine.swap(handedOver);
            }
            for (size_t i = 0; i < mine.size(); ++i)
            {
                if (isDead(mine[i]))
                    ++deadPins;                                                                   // destroyed under the worker's reference: never touched again
                else
                    TextureList::asynchronousLoaderRelease(mine[i]);
            }
        };
        for (int round = 0; round < rounds; ++round)
        {
            const Texture *const t = TextureList::fetch(name);
            if (t)
                t->release();
            if ((round & 63) == 0)
                drain();
        }
        done = true;
        worker.join();
        drain();
        std::printf("B: %d create / release rounds, %lld worker pins; %d textures destroyed with a reference counted (%d of the worker's references dangled)\n", rounds,
                    pins.load(), s_deletedWithReference.load(), deadPins);
        std::fflush(stdout);
        CHECK(s_deletedWithReference.load() == 0, "%d textures were deleted while the worker held a reference", s_deletedWithReference.load());
        CHECK(TextureList::asynchronousLoaderFetchNoCreate(fileName) == nullptr, "the texture is still listed after the last release");
    }

    // the unnamed path: a 1x1 colour texture is in no list; its last release deletes it
    void testUnnamed()
    {
        const int liveBefore = s_live.load();
        const Texture *const t = TextureList::fetch(255, 10, 20, 30);
        CHECK(t != nullptr && t->getReferenceCount() == 1 && t->getCrcString().isEmpty(), "the colour texture");
        if (!t)
            return;
        t->fetch();
        CHECK(t->getReferenceCount() == 2, "count after fetch: %d", t->getReferenceCount());
        t->release();
        CHECK(s_live.load() == liveBefore + 1 && t->getReferenceCount() == 1, "the first release deleted the texture or did not count");
        t->release();
        CHECK(s_live.load() == liveBefore, "the last release did not delete the unnamed texture");
        CHECK(s_deletedWithReference.load() == 0, "the unnamed texture was deleted with a reference counted");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();                                                                     // the CRC strings use the thread data
    MemoryBlockManager::install(false);
    static Gl_api api = RecordingApi::make();
    api.createTextureData = &createRaceTextureData;
    Graphics::installApi(&api);
    GraphicsFileSource source = {};
    source.openFile = &openDds;
    GraphicsFileSources::set(source);
    s_dds = makeDds();
    Texture::install();
    TextureList::install();
    RecordingApi::log().clear();

    const auto start = std::chrono::steady_clock::now();
    testUnnamed();
    for (int run = 0; run < 3; ++run)
        testLostUpdates(run, 1000000);
    testResurrection(1000000);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("live textures at the end: %d; %d DDS opened; %d plugin calls recorded; %.1f s\n", s_live.load(), s_opens.load(), static_cast<int>(RecordingApi::log().size()),
                seconds);
    if (s_failures == 0)
        CHECK(s_live.load() == 0 && TextureList::getNamedTextureCount() == 0, "%d textures were never freed (%d listed)", s_live.load(), TextureList::getNamedTextureCount());
    std::printf("%s (%d failures)\n", s_failures ? "FAILED" : "PASSED", s_failures);
    return s_failures ? 1 : 0;
}
