// CombatSpecialMoveVisualData.cpp -- see CombatSpecialMoveVisualData.h.
#include "CombatSpecialMoveVisualData.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "Tag.h"
#include "TreeFile.h"

#include <algorithm>
#include <cstring>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_CSMV = TAG_STR("CSMV");   // 0x43534d56
    const Tag TAG_0000 = TAG_STR("0000");   // 0x30303030
    const Tag TAG_MOVE = TAG_STR("MOVE");   // 0x4d4f5645

    struct Data   // 0x18 bytes
    {
        Data(int id_, const char *name_, uint32_t valueBits_) : id(id_), name(name_, true), valueBits(valueBits_) {}
        int                 id;      // +0
        PersistentCrcString name;    // +4
        uint32_t            valueBits;   // +0x14, a float kept as 4 raw bytes (the original copies it with integer moves: NaN payloads are preserved)
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Data) == 0x18, "CombatSpecialMoveVisualData::Data is 0x18 bytes (operator new(0x18))");

    std::vector<Data *> s_data;
    bool s_installed = false;
    const TreeFile *s_fileSystem = nullptr;


    // ---------------------------------------------------------------------------------------------------------------------------------------
    // STLport std::sort(first, last) with the comparison id < id as compiled into the original: introsort with a median of three pivot
    // unguarded partition, heap fallback, insertion.  The order of
    // equal ids depends on every one of these steps, so they are ported one to one.
    typedef Data **Iter;

    inline int idOf(const Data *d) { return d->id; }

    // the median of three of first[0], first[n / 2], last[-1] (head, identical code)
    Iter medianOfThree(Iter first, Iter last)
    {
        Iter mid = first + (last - first) / 2;
        Iter back = last - 1;
        const int a = idOf(*first), b = idOf(*mid), c = idOf(*back);
        if (a < b)
        {
            if (b < c)
                return mid;
            return c <= a ? first : back;
        }
        if (c <= a)
            return c <= b ? mid : back;
        return first;
    }

    Iter unguardedPartition(Iter first, Iter last, int pivotId)
    {
        for (;;)
        {
            while (idOf(*first) < pivotId)
                ++first;
            --last;
            while (pivotId < idOf(*last))
                --last;
            if (!(first < last))
                return first;
            std::swap(*first, *last);
            ++first;
        }
    }

    void pushHeap(Iter first, int hole, int top, Data *value)
    {
        while (hole > top)
        {
            const int parent = (hole - 1) / 2;
            if (value->id <= idOf(first[parent]))
                break;
            first[hole] = first[parent];
            hole = parent;
        }
        first[hole] = value;
    }

    void adjustHeap(Iter first, int hole, int len, Data *value)
    {
        const int top = hole;
        int child = 2 * hole + 2;
        while (child < len)
        {
            if (idOf(first[child]) < idOf(first[child - 1]))
                --child;
            first[hole] = first[child];
            hole = child;
            child = 2 * hole + 2;
        }
        if (child == len)
        {
            first[hole] = first[child - 1];
            hole = child - 1;
        }
        pushHeap(first, hole, top, value);
    }

    void makeHeap(Iter first, Iter last)
    {
        const int len = static_cast<int>(last - first);
        if (len < 2)
            return;
        for (int parent = (len - 2) / 2;; --parent)
        {
            adjustHeap(first, parent, len, first[parent]);
            if (parent == 0)
                break;
        }
    }

    void popHeap(Iter first, Iter last)
    {
        Data *value = last[-1];
        last[-1] = *first;
        adjustHeap(first, 0, static_cast<int>(last - first) - 1, value);
    }

    void heapSort(Iter first, Iter last)                           // a partial sort with middle == last
    {
        makeHeap(first, last);
        while (last - first > 1)
        {
            popHeap(first, last);
            --last;
        }
    }

    void linearInsert(Iter first, Iter position, Data *value)
    {
        if (value->id < idOf(*first))
        {
            std::move_backward(first, position, position + 1);
            *first = value;
            return;
        }
        Data *previous = position[-1];
        while (value->id < idOf(previous))
        {
            *position = previous;
            --position;
            previous = position[-1];
        }
        *position = value;
    }

    void unguardedLinearInsert(Iter position, Data *value)
    {
        Data *previous = position[-1];
        while (value->id < idOf(previous))
        {
            *position = previous;
            --position;
            previous = position[-1];
        }
        *position = value;
    }

    void introsortLoop(Iter first, Iter last, int depthLimit)
    {
        while (last - first > 16)
        {
            if (depthLimit == 0)
            {
                heapSort(first, last);
                return;
            }
            --depthLimit;
            const Iter pivot = medianOfThree(first, last);
            const Iter cut = unguardedPartition(first, last, idOf(*pivot));
            introsortLoop(cut, last, depthLimit);
            last = cut;
        }
    }

    void stlportSort(Iter first, Iter last)                        // the inline body of after the loop
    {
        if (first == last)
            return;
        const int count = static_cast<int>(last - first);
        int log2 = 0;
        for (int n = count; n != 1; n >>= 1)
            ++log2;
        if (count > 16)
        {
            // depth limit 2 * floor(log2(count))
            int depthLimit = log2 * 2;
            Iter end = last;
            do
            {
                if (depthLimit == 0)
                {
                    heapSort(first, end);
                    break;
                }
                --depthLimit;
                const Iter pivot = medianOfThree(first, end);
                const Iter cut = unguardedPartition(first, end, idOf(*pivot));
                introsortLoop(cut, end, depthLimit);
                end = cut;
            } while (end - first > 16);
            // final insertion sort: the first 16 guarded, the rest unguarded
            const Iter sixteen = first + 16;
            for (Iter p = first + 1; p != sixteen; ++p)
                linearInsert(first, p, *p);
            for (Iter p = sixteen; p != last; ++p)
                unguardedLinearInsert(p, *p);
            return;
        }
        for (Iter p = first + 1; p != last; ++p)
            linearInsert(first, p, *p);
    }
}

void CombatSpecialMoveVisualData::setFileSystem(const TreeFile *fileSystem) { s_fileSystem = fileSystem; }

void CombatSpecialMoveVisualData::install(const char *fileName)
{
    std::vector<uint8_t> bytes;
    // Iff(fileName, optional = true): a missing file leaves the table empty and install still finishes.
    if (s_fileSystem && fileName && s_fileSystem->open(fileName, bytes))
    {
        Iff iff(std::move(bytes));
        if (iff.enterForm(TAG_CSMV))
        {
            if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
                load_0000(iff);
            // any other version: the retail build formats the tag for a DEBUG_FATAL that is compiled out, then leaves the form unread
            iff.exitForm();
        }
    }
    s_installed = true;
    ExitChain::add(remove, "CombatSpecialMoveVisualData", 0, false);
}

void CombatSpecialMoveVisualData::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    while (!iff.atEndOfForm())
    {
        if (!iff.enterChunk(TAG_MOVE))
            Fatal("CombatSpecialMoveVisualData: expected a MOVE chunk");
        const int id = iff.read_uint8();
        const std::string name = iff.read_string();
        const uint32_t valueBits = iff.read_uint32();   // 4 raw bytes: NaN payloads must survive
        s_data.push_back(new Data(id, name.c_str(), valueBits));
        iff.exitChunk();
    }
    iff.exitForm();
    stlportSort(s_data.data(), s_data.data() + s_data.size());
}

void CombatSpecialMoveVisualData::remove()
{
    for (size_t i = 0; i < s_data.size(); ++i)
        delete s_data[i];
    s_data.clear();
    s_data.shrink_to_fit();
    s_installed = false;
}

bool CombatSpecialMoveVisualData::isInstalled() { return s_installed; }

bool CombatSpecialMoveVisualData::lookup(int moveId, const CrcString *&name, float &value)
{
    // binary search for the first entry with this id (the original runs lower_bound / upper_bound over the equal range and takes the first)
    size_t low = 0, high = s_data.size();
    while (low < high)
    {
        const size_t mid = low + (high - low) / 2;
        if (s_data[mid]->id < moveId)
            low = mid + 1;
        else
            high = mid;
    }
    if (low == s_data.size() || s_data[low]->id != moveId)
    {
        name = nullptr;   // name is cleared on every miss; value is left untouched
        return false;
    }
    name = &s_data[low]->name;
    // the value is copied with an x87 load and store, and an x87 load turns a signalling NaN into a quiet one
    uint32_t bits = s_data[low]->valueBits;
    if ((bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0)
        bits |= 0x00400000u;
    std::memcpy(&value, &bits, 4);
    return true;
}

int CombatSpecialMoveVisualData::getCount() { return static_cast<int>(s_data.size()); }
int CombatSpecialMoveVisualData::getIdAt(int index) { return s_data[static_cast<size_t>(index)]->id; }
const CrcString *CombatSpecialMoveVisualData::getNameAt(int index) { return &s_data[static_cast<size_t>(index)]->name; }
uint32_t CombatSpecialMoveVisualData::getValueBitsAt(int index) { return s_data[static_cast<size_t>(index)]->valueBits; }
