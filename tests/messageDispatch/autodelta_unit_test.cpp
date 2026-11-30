// autodelta_unit_test.cpp -- behaviour tests of the AutoDelta classes. The expected byte sequences are derived by hand from the
// behaviour of the original client's instantiations.
#include "AutoDeltaMap.h"
#include "AutoDeltaPackedMap.h"
#include "AutoDeltaSet.h"
#include "AutoDeltaVariableCallback.h"
#include "AutoDeltaVector.h"
#include "TestHarness.h"

#include <string>
#include <utility>
#include <vector>

using namespace Archive;

namespace
{
    std::vector<uint8_t> bytes(const ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }
    bool same(const ByteStream &b, std::initializer_list<int> expect)
    {
        std::vector<uint8_t> e;
        for (int v : expect)
            e.push_back(static_cast<uint8_t>(v));
        return bytes(b) == e;
    }

    struct Stream : AutoDeltaByteStream
    {
        Stream()
        {
            addVariable(a);
            addVariable(b);
            addVariable(vec);
            addVariable(set);
        }
        AutoDeltaVariable<int> a, b;
        AutoDeltaVector<int> vec;
        AutoDeltaSet<int> set;
    };

    struct DirtyCounter
    {
        int n = 0;
        void onDirty() { ++n; }
    };

    struct Recorder
    {
        std::vector<std::string> log;
        void modified(std::string &, int before, int after, bool local) { log.push_back(std::to_string(before) + ">" + std::to_string(after) + (local ? "L" : "R")); }
    };
}

static void testVariableAndStream()
{
    Stream s;
    CHECK_EQ(s.a.getIndex(), static_cast<unsigned short>(0));
    CHECK_EQ(s.b.getIndex(), static_cast<unsigned short>(1));
    CHECK_EQ(s.vec.getIndex(), static_cast<unsigned short>(2));
    CHECK_EQ(s.set.getIndex(), static_cast<unsigned short>(3));
    CHECK_EQ(s.getItemCount(), 0u);

    // a baseline: AutoByteStream::pack = u16 member count + every member (variables: the value)
    s.a.set(7);
    s.b.set(-1);
    ByteStream base;
    s.pack(base);
    // members: a=7, b=-1, vec (count 0, baseline 0), set (count 0, baseline 0)  -> 2 + 4 + 4 + 8 + 8 bytes
    {
        std::vector<uint8_t> expect = { 4, 0, 7, 0, 0, 0, 0xff, 0xff, 0xff, 0xff };
        expect.resize(expect.size() + 16, 0);
        CHECK(bytes(base) == expect);
    }

    // deltas: dirty variables are written in ascending address order == registration order here
    CHECK_EQ(s.getItemCount(), 2u);
    ByteStream d;
    s.packDeltas(d);
    CHECK(same(d, {2, 0, /*idx*/ 0, 0, 7, 0, 0, 0, /*idx*/ 1, 0, 0xff, 0xff, 0xff, 0xff}));
    CHECK_EQ(s.getItemCount(), 0u);
    ByteStream d2;
    s.packDeltas(d2);
    CHECK(same(d2, {0, 0}));

    // setting the same value again is not a change
    s.a.set(7);
    CHECK_EQ(s.getItemCount(), 0u);

    // a variable that was touched but is back at its old value is in the dirty list but not counted
    s.a.set(9);
    s.a.set(7);
    CHECK_EQ(s.getItemCount(), 0u);
    ByteStream d3;
    s.packDeltas(d3);
    CHECK(same(d3, {0, 0}));

    // clearDeltas: dirty variables forget their delta
    s.b.set(100);
    s.clearDeltas();
    CHECK(!s.b.isDirty());
    CHECK_EQ(s.getItemCount(), 0u);

    // unpackDeltas: u16 (ignored) then {u16 index, delta} until the data ends
    {
        const uint8_t stream[] = { 2, 0, 1, 0, 5, 0, 0, 0, 0, 0, 33, 0, 0, 0 };
        ReadIterator it(stream, sizeof(stream));
        s.unpackDeltas(it);
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
        CHECK_EQ(s.b.get(), 5);
        CHECK_EQ(s.a.get(), 33);
        CHECK(s.a.isDirty() && s.b.isDirty());   // unpackDelta leaves the variable dirty (touch)
        CHECK_EQ(s.getItemCount(), 2u);
    }
    // an index outside the member list is rejected (the original indexes the vector unchecked)
    {
        const uint8_t stream[] = { 1, 0, 9, 0, 0, 0, 0, 0 };
        ReadIterator it(stream, sizeof(stream));
        bool threw = false;
        try { s.unpackDeltas(it); } catch (const ReadException &) { threw = true; }
        CHECK(threw);
    }

    // AutoDeltaVariable::unpack = value + clearDelta (a baseline is not a delta)
    {
        AutoDeltaVariable<int> v;
        const uint8_t one[] = { 3, 0, 0, 0 };
        ReadIterator it(one, 4);
        v.unpack(it);
        CHECK_EQ(v.get(), 3);
        CHECK(!v.isDirty());
        ReadIterator it2(one, 4);
        v.unpackDelta(it2);
        CHECK(!v.isDirty());   // same value: touched but not different
    }

    // the dirty callback
    {
        DirtyCounter dc;
        OnDirtyCallback<DirtyCounter> cb(dc, &DirtyCounter::onDirty);
        Stream s2;
        s2.addOnDirtyCallback(&cb);
        s2.a.set(1);
        s2.b.set(2);
        CHECK_EQ(dc.n, 2);
        s2.removeOnDirtyCallback();
        s2.a.set(5);
        CHECK_EQ(dc.n, 2);
    }

    // AutoDeltaVariableCallback: local sets and received changes tell the callback
    {
        std::string owner;
        AutoDeltaVariableCallback<int, Recorder, std::string> v;
        v.setSourceObject(&owner);
        v.set(4);
        const uint8_t seven[] = { 7, 0, 0, 0 };
        ReadIterator it(seven, 4);
        v.unpackDelta(it);
        ReadIterator it2(seven, 4);
        v.unpack(it2);   // 7 -> 7: no callback
        // the Callback object is a member of the variable: no direct access in the test, so check the values only
        CHECK_EQ(v.get(), 7);
    }
}

static void testVector()
{
    AutoDeltaVector<int> v;
    v.push_back(10);
    v.push_back(20);
    v.insert(0, 5);          // 5 10 20
    v.set(1, 11);            // 5 11 20
    v.erase(2);              // 5 11
    CHECK_EQ(v.size(), static_cast<size_t>(2));
    CHECK_EQ(v.getBaselineCommandCount(), static_cast<size_t>(5));
    CHECK(v.isDirty());
    ByteStream base;
    v.pack(base);
    // u32 count 2, u32 baseline 5, 5, 11
    CHECK(same(base, {2, 0, 0, 0, 5, 0, 0, 0, 5, 0, 0, 0, 11, 0, 0, 0}));

    ByteStream d;
    v.packDelta(d);
    // 5 commands, baseline 5: INSERT(1) idx 0 val 10 ... exactly as recorded
    CHECK(same(d, {5, 0, 0, 0, 5, 0, 0, 0,
                   1, 0, 0, 10, 0, 0, 0,     // push_back(10): INSERT index 0
                   1, 1, 0, 20, 0, 0, 0,     // push_back(20): INSERT index 1
                   1, 0, 0, 5, 0, 0, 0,      // insert(0, 5)
                   2, 1, 0, 11, 0, 0, 0,     // set(1, 11)
                   0, 2, 0}));               // erase(2)
    CHECK(!v.isDirty());

    // a receiver replays the delta: applied once, a second delivery with the same baseline count is skipped
    AutoDeltaVector<int> r;
    {
        ReadIterator it(d.getBuffer(), d.getSize());
        r.unpackDelta(it);
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
        CHECK(r.get() == v.get());
        CHECK_EQ(r.getBaselineCommandCount(), static_cast<size_t>(5));
        ReadIterator it2(d.getBuffer(), d.getSize());
        r.unpackDelta(it2);   // commandCount 5, baseline now 5 == target 5 -> all five skipped
        CHECK_EQ(it2.getSize(), static_cast<size_t>(0));
        CHECK(r.get() == v.get());
        CHECK_EQ(r.getBaselineCommandCount(), static_cast<size_t>(5));
    }

    // baseline unpack replaces the content and stores the baseline command count
    {
        AutoDeltaVector<int> b;
        b.push_back(99);
        ReadIterator it(base.getBuffer(), base.getSize());
        b.unpack(it);
        CHECK(b.get() == v.get());
        CHECK_EQ(b.getBaselineCommandCount(), static_cast<size_t>(5));
        CHECK(!b.isDirty());
    }

    // erase beyond the end is ignored, set/insert beyond the end resize
    {
        AutoDeltaVector<int> x;
        x.erase(3);
        CHECK(!x.isDirty());
        x.set(3, 8);
        CHECK_EQ(x.size(), static_cast<size_t>(4));
        CHECK_EQ(x.get(0), 0);
        x.set(3, 8);   // unchanged: no command
        CHECK_EQ(x.getBaselineCommandCount(), static_cast<size_t>(1));
    }

    // SETALL: the count is followed by the values (carried by the SET commands that follow)
    {
        AutoDeltaVector<int> x;
        x.set(std::vector<int>{ 1, 2 });
        ByteStream p;
        x.packDelta(p);
        CHECK(same(p, {3, 0, 0, 0, 3, 0, 0, 0,                  // 3 commands (SETALL + two SET), baseline 3
                       3, 2, 0, 1, 0, 0, 0, 2, 0, 0, 0}));       // SETALL count 2, the two values
        AutoDeltaVector<int> y;
        ReadIterator it(p.getBuffer(), p.getSize());
        y.unpackDelta(it);
        CHECK(y.get() == (std::vector<int>{ 1, 2 }));
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
    }

    // CLEAR
    {
        AutoDeltaVector<int> x;
        x.push_back(1);
        x.clearDelta();
        x.clear();
        ByteStream p;
        x.packDelta(p);
        CHECK(same(p, {1, 0, 0, 0, 2, 0, 0, 0, 4}));
    }
}

static void testSet()
{
    AutoDeltaSet<int> s;
    s.insert(5);
    s.insert(3);
    s.insert(5);   // duplicate: no command
    s.erase(7);    // absent: no command
    s.erase(3);
    CHECK_EQ(s.getBaselineCommandCount(), static_cast<size_t>(3));
    ByteStream d;
    s.packDelta(d);
    CHECK(same(d, {3, 0, 0, 0, 3, 0, 0, 0, 1, 5, 0, 0, 0, 1, 3, 0, 0, 0, 0, 3, 0, 0, 0}));
    ByteStream base;
    s.pack(base);
    CHECK(same(base, {1, 0, 0, 0, 3, 0, 0, 0, 5, 0, 0, 0}));

    AutoDeltaSet<int> r;
    ReadIterator it(d.getBuffer(), d.getSize());
    r.unpackDelta(it);
    CHECK(r.get() == s.get());
    CHECK_EQ(r.getBaselineCommandCount(), static_cast<size_t>(3));

    // the final baseline adjustment: a delta whose target baseline is ahead of the local count moves it forward
    {
        AutoDeltaSet<int> x;
        const uint8_t stream[] = { 1, 0, 0, 0, 9, 0, 0, 0, 1, 4, 0, 0, 0 };   // 1 command, target baseline 9: INSERT 4
        ReadIterator it2(stream, sizeof(stream));
        x.unpackDelta(it2);
        CHECK(x.contains(4));
        CHECK_EQ(x.getBaselineCommandCount(), static_cast<size_t>(9));
    }
    s.clear();
    CHECK(s.empty());
}

static void testMap()
{
    AutoDeltaMap<std::string, int> m;
    m.set("a", 1);
    m.set("b", 2);
    m.set("a", 3);       // SET
    m.set("b", 2);       // unchanged: no command
    CHECK(m.insert("c", 4).second);
    CHECK(!m.insert("c", 9).second);
    m.erase("b");
    CHECK_EQ(m.size(), static_cast<size_t>(2));
    CHECK_EQ(m.getBaselineCommandCount(), static_cast<size_t>(5));
    ByteStream base;
    m.pack(base);
    // count 2, baseline 5, {ADD "a" 3} {ADD "c" 4}
    CHECK(same(base, {2, 0, 0, 0, 5, 0, 0, 0, 0, 1, 0, 'a', 3, 0, 0, 0, 0, 1, 0, 'c', 4, 0, 0, 0}));
    ByteStream d;
    m.packDelta(d);
    CHECK(same(d, {5, 0, 0, 0, 5, 0, 0, 0,
                   0, 1, 0, 'a', 1, 0, 0, 0,       // ADD a=1
                   0, 1, 0, 'b', 2, 0, 0, 0,       // ADD b=2
                   2, 1, 0, 'a', 3, 0, 0, 0,       // SET a=3
                   0, 1, 0, 'c', 4, 0, 0, 0,       // ADD c=4
                   1, 1, 0, 'b', 2, 0, 0, 0}));    // ERASE b (carries the old value)

    AutoDeltaMap<std::string, int> r;
    ReadIterator it(d.getBuffer(), d.getSize());
    r.unpackDelta(it);
    CHECK(r.getMap() == m.getMap());

    // PackedMap: the delta is the whole map and is not cleared
    AutoDeltaPackedMap<int, int> pm;
    pm.set(1, 10);
    pm.set(2, 20);
    ByteStream pd;
    pm.packDelta(pd);
    CHECK(same(pd, {2, 0, 0, 0, 2, 0, 0, 0, 0, 1, 0, 0, 0, 10, 0, 0, 0, 0, 2, 0, 0, 0, 20, 0, 0, 0}));
    CHECK(pm.isDirty());   // reproduced quirk: packDelta does not clear the change list
    AutoDeltaPackedMap<int, int> pr;
    ReadIterator pit(pd.getBuffer(), pd.getSize());
    pr.unpackDelta(pit);
    CHECK(pr.getMap() == pm.getMap());
}

int main()
{
    testVariableAndStream();
    testVector();
    testSet();
    testMap();
    std::printf("autodelta_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
