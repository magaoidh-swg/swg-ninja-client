// w21_04_graphics_test.cpp -- Graphics::drawExtent through the recording graphics plugin (tests/common/StubGraphicsApi.h): a BoxExtent is drawn
// as the box of its min / max (drawBox), any other Extent as three "circles" about the X, Y and Z axes with 0x14 segments (drawCircle, which
// draws a box around the sphere), each drawn in the colour given.  The vertex data of every buffer set is compared with the primitives called directly.
#include "BoxExtent.h"
#include "Colors.h"
#include "Extent.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "StubGraphicsApi.h"
#include "Vector.h"

#include <cstdio>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

    typedef std::vector<std::vector<uint8_t> > Drawn;

    // the stub plugin has no dynamic index buffers (the particle emitters draw without indices); the debug primitives draw indexed line lists
    class FakeDynamicIndexData : public DynamicIndexBufferGraphicsData
    {
    public:
        virtual Index *lock(int numberOfIndices) { storage.assign(static_cast<size_t>(numberOfIndices) + 2, static_cast<Index>(0xcdcd)); return storage.data(); }
        virtual void unlock() {}
        std::vector<Index> storage;
    };
    DynamicIndexBufferGraphicsData *__cdecl createDynamicIndex() { return new FakeDynamicIndexData; }

    // the debug primitives destroy their dynamic vertex buffer when they return, so the bytes are copied at the moment the plugin is handed the buffer
    Drawn g_captured;
    void (__cdecl *g_recordedSetVertexBuffer)(const HardwareVertexBuffer &) = nullptr;
    void __cdecl captureVertexBuffer(const HardwareVertexBuffer &vertexBuffer)
    {
        std::vector<uint8_t> bytes;
        int count = 0;
        if (StubGraphicsApi::vertexBufferBytes(&vertexBuffer, bytes, count))
            g_captured.push_back(bytes);
        g_recordedSetVertexBuffer(vertexBuffer);
    }

    // the vertex data of every buffer handed over since the last call, in order; the slots of all plugin calls (the draws and the state changes around them) too
    Drawn drawn(std::vector<int> *slots = nullptr)
    {
        std::vector<RecordingApi::Call> log;
        log.swap(RecordingApi::log());
        if (slots)
            for (size_t i = 0; i < log.size(); ++i)
                slots->push_back(log[i].slot);
        Drawn result;
        result.swap(g_captured);
        return result;
    }

    void testBox()
    {
        std::printf("-- a BoxExtent is drawn as its box\n");
        const AxialBox box(Vector(-1.0f, -2.0f, -3.0f), Vector(4.0f, 5.0f, 6.0f));
        Graphics::drawBox(box.getMin(), box.getMax(), VectorArgb::solidRed);
        std::vector<int> expectedSlots;
        const Drawn expected = drawn(&expectedSlots);
        CHECK(expected.size() == 1 && !expected[0].empty());

        const BoxExtent extent(box);
        Graphics::drawExtent(&extent, VectorArgb::solidRed);
        std::vector<int> slots;
        const Drawn actual = drawn(&slots);
        CHECK(actual == expected);
        if (slots != expectedSlots)
        {
            std::printf("expected slots:");
            for (size_t i = 0; i < expectedSlots.size(); ++i)
                std::printf(" %d", expectedSlots[i]);
            std::printf("\n   actual slots:");
            for (size_t i = 0; i < slots.size(); ++i)
                std::printf(" %d", slots[i]);
            std::printf("\n");
        }
        CHECK(slots == expectedSlots && !slots.empty());

        // the colour is part of the vertex data
        Graphics::drawExtent(&extent, VectorArgb::solidGreen);
        const Drawn green = drawn();
        CHECK(green.size() == 1 && green != expected);

        // a null extent draws nothing
        Graphics::drawExtent(nullptr, VectorArgb::solidRed);
        CHECK(drawn().empty());
    }

    void testSphere()
    {
        std::printf("-- any other Extent is drawn as its bounding sphere: three circles\n");
        const Vector center(10.0f, 20.0f, 30.0f);
        const float radius = 2.5f;
        for (int axis = 0; axis < 3; ++axis)
            Graphics::drawCircle(center, axis == 0 ? Vector::unitX : axis == 1 ? Vector::unitY : Vector::unitZ, radius, 0x14, VectorArgb::solidMagenta);
        const Drawn expected = drawn();
        CHECK(expected.size() == 3);

        const Extent extent(center, radius);
        Graphics::drawExtent(&extent, VectorArgb::solidMagenta);
        const Drawn actual = drawn();
        CHECK(actual.size() == 3 && actual == expected);
        // the circle is a box around the sphere: its eight corners, centre +- radius
        if (!actual.empty())
            CHECK(actual[0] == actual[1] && actual[1] == actual[2]);   // the normal is not used by the original's circle: all three boxes are the same
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    StubGraphicsApi::install();
    StubGraphicsApi::api().createDynamicIndexBufferData = &createDynamicIndex;
    g_recordedSetVertexBuffer = StubGraphicsApi::api().setVertexBuffer;
    StubGraphicsApi::api().setVertexBuffer = &captureVertexBuffer;
    Graphics::installApi(&StubGraphicsApi::api());
    RecordingApi::log().clear();   // the install calls
    testBox();
    testSphere();
    std::printf("w21_04_graphics_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
