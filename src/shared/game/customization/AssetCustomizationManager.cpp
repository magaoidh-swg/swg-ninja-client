// AssetCustomizationManager.cpp -- see AssetCustomizationManager.h.
#include "AssetCustomizationManager.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "Tag.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    const Tag TAG_ACST = TAG_STR("ACST");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_CIDX = TAG_STR("CIDX");
    const Tag TAG_DEFV = TAG_STR("DEFV");
    const Tag TAG_IRNG = TAG_STR("IRNG");
    const Tag TAG_LIDX = TAG_STR("LIDX");
    const Tag TAG_LLST = TAG_STR("LLST");
    const Tag TAG_NAME = TAG_STR("NAME");
    const Tag TAG_PNOF = TAG_STR("PNOF");
    const Tag TAG_RTYP = TAG_STR("RTYP");
    const Tag TAG_UCMP = TAG_STR("UCMP");
    const Tag TAG_UIDX = TAG_STR("UIDX");
    const Tag TAG_ULST = TAG_STR("ULST");
    const Tag TAG_VNOF = TAG_STR("VNOF");

    // The packed tables (3 / 5 / 5 / 6 byte elements) are kept as raw little-endian bytes exactly as the file stores them, like the original, and read
    // through byte accessors.
    struct PackedTable
    {
        std::vector<uint8_t> bytes;
        size_t count;   // number of elements
        PackedTable() : count(0) {}
        const uint8_t *element(size_t index, size_t width) const { return bytes.data() + index * width; }
    };

    std::vector<char>     s_nameDataBlock;            // NAME / size
    std::vector<uint16_t> s_paletteIdNameOffsetMap;   // PNOF
    std::vector<uint16_t> s_variableIdNameOffsetMap;  // VNOF
    std::vector<int32_t>  s_defaultValueMap;          // DEFV
    std::vector<int32_t>  s_intRangeMap;              // IRNG (pairs min, max)
    std::vector<uint16_t> s_rangeTypeMap;             // RTYP
    PackedTable           s_variableUsageMap;         // UCMP  3 bytes {variableId, rangeId, defaultId}
    std::vector<uint16_t> s_variableUsageList;        // ULST
    PackedTable           s_usageIndex;               // UIDX  5 bytes {uint16 assetId, uint16 listStart, uint8 count}
    std::vector<uint16_t> s_linkList;                 // LLST
    PackedTable           s_linkIndex;                // LIDX  5 bytes
    PackedTable           s_crcLookupTable;           // CIDX  6 bytes {uint32 crc, uint16 assetId}
    bool                  s_installed;

    uint16_t rd16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
    uint32_t rd32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24); }

    // one chunk read whole into a table of fixed width elements (count = chunk length / width)
    void readChunk(Iff &iff, Tag tag, size_t width, std::vector<uint8_t> &bytes, size_t &count)
    {
        iff.enterChunk(tag);
        count = iff.getChunkLengthLeft() / width;
        bytes.assign(count * width, 0);
        if (count)
            iff.read_bytes(bytes.data(), count * width);
        iff.exitChunk();
    }
    void readPacked(Iff &iff, Tag tag, size_t width, PackedTable &table) { readChunk(iff, tag, width, table.bytes, table.count); }
    void readUint16(Iff &iff, Tag tag, std::vector<uint16_t> &table)
    {
        std::vector<uint8_t> bytes;
        size_t count;
        readChunk(iff, tag, 2, bytes, count);
        table.resize(count);
        for (size_t i = 0; i < count; ++i)
            table[i] = rd16(&bytes[i * 2]);
    }
    void readInt32(Iff &iff, Tag tag, size_t elementsPerEntry, std::vector<int32_t> &table)
    {
        std::vector<uint8_t> bytes;
        size_t count;
        readChunk(iff, tag, 4 * elementsPerEntry, bytes, count);
        table.resize(count * elementsPerEntry);
        for (size_t i = 0; i < table.size(); ++i)
            table[i] = static_cast<int32_t>(rd32(&bytes[i * 4]));
    }

    // the MSVC CRT bsearch (same midpoint choice, which matters when keys repeat)
    const uint8_t *legacyBsearch(const void *key, const uint8_t *base, size_t num, size_t width, int (*compare)(const void *, const uint8_t *))
    {
        const uint8_t *lo = base;
        const uint8_t *hi = base + (num - 1) * width;
        while (num != 0 && lo <= hi)
        {
            const size_t half = num / 2;
            if (half == 0)
                return compare(key, lo) ? nullptr : lo;
            const uint8_t *mid = lo + ((num & 1) ? half : half - 1) * width;
            const int result = compare(key, mid);
            if (result == 0)
                return mid;
            if (result < 0)
            {
                hi = mid - width;
                num = (num & 1) ? half : half - 1;
            }
            else
            {
                lo = mid + width;
                num = half;
            }
        }
        return nullptr;
    }

    // the key's 16-bit value minus the element's: three way unsigned compare of the CRC
    int compare_uint16(const void *key, const uint8_t *element) { return static_cast<int>(*static_cast<const uint16_t *>(key)) - static_cast<int>(rd16(element)); }
    int compare_uint32(const void *key, const uint8_t *element)
    {
        const uint32_t a = *static_cast<const uint32_t *>(key);
        const uint32_t b = rd32(element);
        if (a < b)
            return -1;
        return b < a ? 1 : 0;
    }

    const uint8_t *lookupIndexEntry(const PackedTable &index, int assetId)
    {
        const uint16_t key = static_cast<uint16_t>(assetId);
        return legacyBsearch(&key, index.bytes.data(), index.count, 5, compare_uint16);
    }

    const char *getNameFromOffset(int offset) { return s_nameDataBlock.data() + offset; }
    const char *getPaletteNameFromPaletteId(int id) { return getNameFromOffset(s_paletteIdNameOffsetMap[static_cast<size_t>(id - 1)]); }
    const char *getVariableNameFromVariableId(int id) { return getNameFromOffset(s_variableIdNameOffsetMap[static_cast<size_t>(id - 1)]); }
    int getDefaultValueFromDefaultId(int id) { return s_defaultValueMap[static_cast<size_t>(id - 1)]; }

    void addVariablesForAssetAndLinks(int assetId, CustomizationData &customizationData, bool skipSharedOwnerVariables, int &addedVariableCount)
    {
        const uint8_t *usageIndexEntry = lookupIndexEntry(s_usageIndex, assetId);
        if (usageIndexEntry)
        {
            const int startIndex = rd16(usageIndexEntry + 2);
            const int endIndex = startIndex + usageIndexEntry[4];
            for (int i = startIndex; i < endIndex; ++i)
            {
                const uint8_t *usage = s_variableUsageMap.element(static_cast<size_t>(s_variableUsageList[static_cast<size_t>(i)] - 1), 3);
                const char *variablePathName = getVariableNameFromVariableId(usage[0]);
                if (skipSharedOwnerVariables && std::strncmp(variablePathName, "/shared_owner/", 14) == 0)
                    continue;

                const std::string variablePathName2(variablePathName);
                if (customizationData.findVariable(variablePathName2))   // it also creates the missing local directories
                    continue;

                const int defaultValue = getDefaultValueFromDefaultId(usage[2]);

                // rangeType word: bit 15 = palette, low 15 bits = id into the palette / int-range table
                const uint16_t rangeType = s_rangeTypeMap[static_cast<size_t>(usage[1] - 1)];
                const bool isPalette = (rangeType & 0x8000) != 0;
                const int idForRealType = rangeType & 0x7fff;

                CustomizationVariable *variable;
                if (isPalette)
                {
                    const char *const paletteName = getPaletteNameFromPaletteId(idForRealType);
                    PaletteArgb *const palette = PaletteArgbList::fetch(TemporaryCrcString(paletteName, true));
                    if (!palette)
                        continue;
                    variable = new PaletteColorCustomizationVariable(palette, defaultValue);
                    palette->release();
                }
                else
                {
                    const size_t at = static_cast<size_t>(idForRealType - 1) * 2;
                    variable = new BasicRangedIntCustomizationVariable(s_intRangeMap[at], defaultValue, s_intRangeMap[at + 1]);
                }

                customizationData.addVariableTakeOwnership(variablePathName2, variable);
                ++addedVariableCount;
            }
        }

        const uint8_t *linkIndexEntry = lookupIndexEntry(s_linkIndex, assetId);
        if (linkIndexEntry)
        {
            const int startIndex = rd16(linkIndexEntry + 2);
            const int endIndex = startIndex + linkIndexEntry[4];
            for (int i = startIndex; i < endIndex; ++i)
                addVariablesForAssetAndLinks(s_linkList[static_cast<size_t>(i)], customizationData, skipSharedOwnerVariables, addedVariableCount);
        }
    }

    void load_0000(Iff &iff)
    {
        iff.enterForm(TAG_0000);
        {
            iff.enterChunk(TAG_NAME);
            const size_t size = iff.getChunkLengthLeft();
            s_nameDataBlock.assign(size, 0);
            if (size)
                iff.read_bytes(s_nameDataBlock.data(), size);
            iff.exitChunk();
        }
        readUint16(iff, TAG_PNOF, s_paletteIdNameOffsetMap);
        readUint16(iff, TAG_VNOF, s_variableIdNameOffsetMap);
        readInt32(iff, TAG_DEFV, 1, s_defaultValueMap);
        readInt32(iff, TAG_IRNG, 2, s_intRangeMap);
        readUint16(iff, TAG_RTYP, s_rangeTypeMap);
        readPacked(iff, TAG_UCMP, 3, s_variableUsageMap);
        readUint16(iff, TAG_ULST, s_variableUsageList);
        readPacked(iff, TAG_UIDX, 5, s_usageIndex);
        readUint16(iff, TAG_LLST, s_linkList);
        readPacked(iff, TAG_LIDX, 5, s_linkIndex);
        readPacked(iff, TAG_CIDX, 6, s_crcLookupTable);
        iff.exitForm();
    }
}

void AssetCustomizationManager::load(Iff &iff)
{
    iff.enterForm(TAG_ACST);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        load_0000(iff);
        iff.exitForm();
        return;
    }
    Fatal("unsupported AssetCustomizationManager file version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

void AssetCustomizationManager::install(char const *filename)
{
    Iff iff;
    if (!IffSource::open(filename, iff, true))
        Fatal("AssetCustomizationManager data file [%s] does not exist or failed to open.  This is likely a configuration file issue.", filename);
    load(iff);
    s_installed = true;
    ExitChain::add(&AssetCustomizationManager::remove, "AssetCustomizationManager", 0, false);
}

// frees every table and zeroes pointers and counts (operator delete)
void AssetCustomizationManager::remove()
{
    s_installed = false;
    s_nameDataBlock.clear();
    s_paletteIdNameOffsetMap.clear();
    s_variableIdNameOffsetMap.clear();
    s_defaultValueMap.clear();
    s_intRangeMap.clear();
    s_rangeTypeMap.clear();
    s_variableUsageMap = PackedTable();
    s_variableUsageList.clear();
    s_usageIndex = PackedTable();
    s_linkList.clear();
    s_linkIndex = PackedTable();
    s_crcLookupTable = PackedTable();
}

bool AssetCustomizationManager::isInstalled() { return s_installed; }

int AssetCustomizationManager::getAssetCount() { return static_cast<int>(s_crcLookupTable.count); }

// bsearch the CRC table with the asset name's CRC; the asset id of the entry, 0 when absent
int AssetCustomizationManager::lookupAssetId(CrcString const &assetName)
{
    const uint32_t key = assetName.getCrc();
    const uint8_t *entry = legacyBsearch(&key, s_crcLookupTable.bytes.data(), s_crcLookupTable.count, 6, compare_uint32);
    return entry ? rd16(entry + 4) : 0;
}

int AssetCustomizationManager::addCustomizationVariablesForAsset(CrcString const &assetName, CustomizationData &customizationData, bool skipSharedOwnerVariables)
{
    const int assetId = lookupAssetId(assetName);
    if (assetId == 0)
        return 0;
    int addedVariableCount = 0;
    addVariablesForAssetAndLinks(assetId, customizationData, skipSharedOwnerVariables, addedVariableCount);
    return addedVariableCount;
}
