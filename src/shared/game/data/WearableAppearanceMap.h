// WearableAppearanceMap.h -- (source wearable appearance, wearer appearance) -> replacement wearable appearance, or "forbidden".
// Table datatables/appearance/wearable_appearance_map.iff, columns source_wearable_appearance_name / wearer_appearance_name /
// mapped_wearable_appearance_name; the cell "x" (static std::string, built by the initialiser from the pooled literal
// used ":block") means the wearable is forbidden for that wearer. Found by the differential test: the original code ran on a synthetic ":block" row and did not forbid it.
//
#ifndef SWG_SHARED_GAME_DATA_WEARABLEAPPEARANCEMAP_H
#define SWG_SHARED_GAME_DATA_WEARABLEAPPEARANCEMAP_H

class CrcString;

class WearableAppearanceMap
{
public:
    class MapResult
    {
    public:
        MapResult(bool hasMapping, bool wearableIsForbidden, const CrcString *mapped)
            : m_hasMapping(hasMapping), m_wearableIsForbidden(wearableIsForbidden), m_mapped(mapped) {}
        bool hasMapping() const { return m_hasMapping; }
        bool isWearableForbidden() const { return m_wearableIsForbidden; }
        const CrcString *getMappedWearableAppearanceName() const { return m_mapped; }
    private:
        bool m_hasMapping;
        bool m_wearableIsForbidden;
        const CrcString *m_mapped;
    };

    static void install(const char *filename);
    static void remove();
    static bool isInstalled();
    static MapResult getMapResultForWearableAndWearer(const CrcString &sourceWearableAppearanceName, const CrcString &wearerAppearanceName);
    static int getEntryCount();                                                           // test support
};

#endif
