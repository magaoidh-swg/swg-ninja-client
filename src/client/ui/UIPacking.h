// UIPacking.h -- widget size/location packing rules ("PackSize" / "PackLocation" properties) and the preset-name manager.
#ifndef SWG_CLIENT_UI_UIPACKING_H
#define SWG_CLIENT_UI_UIPACKING_H

#include "UITypes.h"

#include <map>
#include <string>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace UIPacking
{
    struct Rational
    {
        int32_t numerator;
        int32_t denominator;
        Rational() : numerator(1), denominator(1) {}
        Rational(int32_t n, int32_t d) : numerator(n), denominator(d) {}
        void set(int32_t n, int32_t d) { numerator = n; denominator = d; }
    };

    struct SizeInfo
    {
        enum Type { Fixed = 0, Absolute = 1, HalfAbsolute = 2, Proportional = 3, UserDefined = 4 };
        static const size_t MAX_AUTO_TYPES = 3;

        int32_t m_type;
        Rational m_proportion;
        float m_userProportion;

        SizeInfo() : m_type(Fixed), m_proportion(2, 3), m_userProportion(0.5f) {}
        long performPacking(int wNear, int wFar, int pFar) const;
        void resetInfo(long wSize, long pSize);
    };

    struct LocationInfo
    {
        enum Region { Near = 0, Center = 1, Far = 2 };
        enum Type { Fixed = 0, Proportional = 1, UserDefined = 2 };
        static const size_t MAX_REGIONS = 2;
        static const size_t MAX_AUTO_TYPES = 1;

        int32_t m_type;
        int32_t m_widgetRegion;
        int32_t m_parentRegion;
        Rational m_proportion;
        float m_userProportion;

        LocationInfo() : m_type(Fixed), m_widgetRegion(Near), m_parentRegion(Near), m_proportion(), m_userProportion(0.5f) {}
        long getFixedDistance() const { return m_proportion.numerator; }
        void findPackingPoints(long wNear, long wFar, long pFar, long &wPoint, long &pPoint) const;
        void resetInfo(long wNear, long wFar, long pFar);
        long performPacking(int wNear, int wFar, int pFar) const;
        bool rulesMatch(const LocationInfo &rhs) const;
    };

    SWG_ORIGINAL_LAYOUT(sizeof(Rational) == 8 && sizeof(SizeInfo) == 0x10 && sizeof(LocationInfo) == 0x18, "recovered packing layouts");

    // Preset-name lookup (case-insensitive): "Fixed", "F", "NearFixedNear", "NFN", "Left", "LeftFixed", ...
    class Manager
    {
    public:
        Manager();
        ~Manager();
        const LocationInfo *getLocationInfo(const std::string &name) const;
        const SizeInfo *getSizeInfo(const std::string &name) const;
    private:
        Manager(const Manager &);
        Manager &operator=(const Manager &);
        struct CompareNoCase { bool operator()(const std::string &a, const std::string &b) const; };
        std::map<std::string, SizeInfo *, CompareNoCase> m_sizeInfoMap;
        std::map<std::string, LocationInfo *, CompareNoCase> m_locationInfoMap;
    };
}

#endif
