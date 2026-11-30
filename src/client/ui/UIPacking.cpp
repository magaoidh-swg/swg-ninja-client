// UIPacking.cpp -- see UIPacking.h.
#include "UIPacking.h"

#include "UIString.h"

#include <set>
#include <vector>

namespace UIPacking
{
    namespace
    {
        // x87 sequence `fild num; fimul a; fidiv den; call _ftol` with the retail 24-bit precision control word
        long ftolMulDiv(long num, long a, long den)
        {
            const float product = static_cast<float>(static_cast<double>(num) * static_cast<double>(a));   // exact in double, one rounding to 24 bits
            const float quotient = product / static_cast<float>(den);
            return UIFtol(quotient);                                                                          // _ftol: truncate
        }

        // x87 sequence `fild a; fmul dword userProportion; call _ftol`
        long ftolMulUser(long a, float user)
        {
            const float product = static_cast<float>(static_cast<double>(a) * static_cast<double>(user));
            return UIFtol(product);
        }
    }

    long SizeInfo::performPacking(int wNear, int wFar, int pFar) const
    {
        long result = wFar - wNear;
        switch (m_type)
        {
        case Fixed:
            break;
        case Absolute:
            result = pFar - m_proportion.numerator;
            break;
        case HalfAbsolute:
            result = pFar / 2 - m_proportion.numerator;
            break;
        case Proportional:
            result = ftolMulDiv(m_proportion.numerator, pFar, m_proportion.denominator);
            break;
        case UserDefined:
            result = ftolMulUser(pFar, m_userProportion);
            break;
        default:
            break;
        }
        return result;
    }

    void SizeInfo::resetInfo(long wSize, long pSize)
    {
        switch (m_type)
        {
        case Absolute:
            m_proportion.set(static_cast<int32_t>(pSize - wSize), 1);
            break;
        case HalfAbsolute:
            m_proportion.set(static_cast<int32_t>(pSize / 2 - wSize), 1);
            break;
        case Proportional:
            if (pSize != 0)
                m_proportion.set(static_cast<int32_t>(wSize), static_cast<int32_t>(pSize));
            else
                m_proportion.set(1, 2);
            break;
        default:
            break;
        }
    }

    bool LocationInfo::rulesMatch(const LocationInfo &rhs) const
    {
        return m_type == rhs.m_type && m_widgetRegion == rhs.m_widgetRegion && m_parentRegion == rhs.m_parentRegion;
    }

    void LocationInfo::findPackingPoints(long wNear, long wFar, long pFar, long &wPoint, long &pPoint) const
    {
        switch (m_widgetRegion)
        {
        case Near:   wPoint = wNear; break;
        case Center: wPoint = (wNear + wFar) / 2; break;
        case Far:    wPoint = wFar; break;
        default:     break;
        }
        switch (m_parentRegion)
        {
        case Near:   pPoint = 0; break;
        case Center: pPoint = pFar / 2; break;
        case Far:    pPoint = pFar; break;
        default:     break;
        }
    }

    long LocationInfo::performPacking(int wNear, int wFar, int pFar) const
    {
        switch (m_type)
        {
        case Fixed:
        {
            long wPoint = 0, pPoint = 0;
            findPackingPoints(wNear, wFar, pFar, wPoint, pPoint);
            return wNear + getFixedDistance() - (wPoint - pPoint);
        }
        case Proportional:
        {
            long wPoint = 0, pPoint = 0;
            findPackingPoints(wNear, wFar, pFar, wPoint, pPoint);
            const long desired = ftolMulDiv(m_proportion.numerator, pFar, m_proportion.denominator);
            return wNear + desired - (wPoint - pPoint);
        }
        case UserDefined:
        {
            const long width = wFar - wNear;
            if (width == 0)
                return 0;
            return ftolMulUser(pFar, m_userProportion) * 2 / width;
        }
        default:
            break;
        }
        return wNear;
    }

    void LocationInfo::resetInfo(long wNear, long wFar, long pFar)
    {
        long wPoint = 0, pPoint = 0;
        findPackingPoints(wNear, wFar, pFar, wPoint, pPoint);
        if (m_type == Fixed)
        {
            m_proportion.numerator = static_cast<int32_t>(wPoint - pPoint);
        }
        else if (m_type == Proportional)
        {
            if (pFar == 0)
                m_proportion.set(1, 1);
            m_proportion.set(static_cast<int32_t>(wPoint - pPoint), static_cast<int32_t>(pFar));
        }
    }

    // ------------------------------------------------------------------------------------------------------------ Manager

    bool Manager::CompareNoCase::operator()(const std::string &a, const std::string &b) const
    {
        const char *pa = a.c_str();
        const char *pb = b.c_str();
        for (;; ++pa, ++pb)
        {
            const unsigned ca = UICType::toLower(static_cast<unsigned char>(*pa));
            const unsigned cb = UICType::toLower(static_cast<unsigned char>(*pb));
            if (ca != cb)
                return ca < cb;
            if (ca == 0)
                return false;
        }
    }

    namespace
    {
        const char *const s_packSizeNames[] = { "Fixed", "Absolute", "HalfAbsolute", "Proportional" };
        const char *const s_packSizeAbbrevs[] = { "F", "A", "H", "P" };
        const char *const s_regionNames[] = { "Near", "Center", "Far" };
        const char *const s_regionAbbrevs[] = { "N", "C", "F" };
        const char *const s_locationTypeNames[] = { "Fixed", "Proportional" };
        const char *const s_locationTypeAbbrevs[] = { "F", "P" };

        const char *const s_nearFixedNearNames[] = { "Left", "LeftFixed", "LeftFixedLeft", "Top", "TopFixed", "TopFixedTop", nullptr };
        const char *const s_nearFixedFarNames[] = { "Right", "LeftFixedRight", "Bottom", "TopFixedBottom", nullptr };
        const char *const s_farFixedFarNames[] = { "RightFixed", "RightFixedRight", "BottomFixed", nullptr };
        const char *const s_nearFixedCenterNames[] = { "Center", "LeftFixedCenter", "TopFixedCenter", nullptr };
        const char *const s_farFixedCenterNames[] = { "RightFixedCenter", "BottomFixedCenter", nullptr };
        const char *const s_centerProportionalNearNames[] = { "Proportional", "CenterProportionalLeft", "CenterProportionalTop", nullptr };
        const char *const s_nearProportionalNearNames[] = { "LeftProportional", "TopProportional", nullptr };
        const char *const s_farProportionalFarNames[] = { "RightProportional", "BottomProportional", nullptr };

        // [type][widget region][parent region]
        const char *const *aliasesFor(size_t type, size_t widget, size_t parent)
        {
            if (type == 0)
            {
                if (widget == 0)
                    return parent == 0 ? s_nearFixedNearNames : (parent == 1 ? s_nearFixedCenterNames : s_nearFixedFarNames);
                if (widget == 2)
                    return parent == 1 ? s_farFixedCenterNames : (parent == 2 ? s_farFixedFarNames : nullptr);
                return nullptr;
            }
            if (widget == 0 && parent == 0)
                return s_nearProportionalNearNames;
            if (widget == 1 && parent == 0)
                return s_centerProportionalNearNames;
            if (widget == 2 && parent == 2)
                return s_farProportionalFarNames;
            return nullptr;
        }
    }

    Manager::Manager()
    {
        for (size_t i = 0; i <= SizeInfo::MAX_AUTO_TYPES; ++i)
        {
            SizeInfo *info = new SizeInfo;
            info->m_type = static_cast<int32_t>(i);
            m_sizeInfoMap.insert(std::make_pair(std::string(s_packSizeNames[i]), info));
            m_sizeInfoMap.insert(std::make_pair(std::string(s_packSizeAbbrevs[i]), info));
        }
        for (size_t i = 0; i <= LocationInfo::MAX_AUTO_TYPES; ++i)
            for (size_t j = 0; j <= LocationInfo::MAX_REGIONS; ++j)
                for (size_t k = 0; k <= LocationInfo::MAX_REGIONS; ++k)
                {
                    LocationInfo *info = new LocationInfo;
                    info->m_type = static_cast<int32_t>(i);
                    info->m_widgetRegion = static_cast<int32_t>(j);
                    info->m_parentRegion = static_cast<int32_t>(k);
                    std::string abbrev;
                    abbrev.append(1, s_regionAbbrevs[j][0]);
                    abbrev.append(1, s_locationTypeAbbrevs[i][0]);
                    abbrev.append(1, s_regionAbbrevs[k][0]);
                    m_locationInfoMap.insert(std::make_pair(abbrev, info));
                    std::string full = std::string(s_regionNames[j]) + s_locationTypeNames[i] + s_regionNames[k];
                    m_locationInfoMap.insert(std::make_pair(full, info));
                    const char *const *aliases = aliasesFor(i, j, k);
                    for (size_t a = 0; aliases && aliases[a]; ++a)
                        m_locationInfoMap.insert(std::make_pair(std::string(aliases[a]), info));
                }
    }

    Manager::~Manager()
    {
        std::set<LocationInfo *> locations;
        for (auto &e : m_locationInfoMap)
            locations.insert(e.second);
        for (LocationInfo *l : locations)
            delete l;
        std::set<SizeInfo *> sizes;
        for (auto &e : m_sizeInfoMap)
            sizes.insert(e.second);
        for (SizeInfo *s : sizes)
            delete s;
    }

    const LocationInfo *Manager::getLocationInfo(const std::string &name) const
    {
        const auto it = m_locationInfoMap.find(name);
        return it != m_locationInfoMap.end() ? it->second : nullptr;
    }

    const SizeInfo *Manager::getSizeInfo(const std::string &name) const
    {
        const auto it = m_sizeInfoMap.find(name);
        return it != m_sizeInfoMap.end() ? it->second : nullptr;
    }
}
