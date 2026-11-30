// UniqueNameList.cpp -- see UniqueNameList.h.
#include "UniqueNameList.h"
#include "StateGraphCommon.h"

#include <algorithm>

namespace StateGraph
{
    struct UniqueNameList::NameInfo
    {
        NameInfo(const SharedCrcLowerString &name, int index) : m_name(name), m_index(index) {}
        SharedCrcLowerString m_name;
        int                  m_index;
    };

    UniqueNameList::UniqueNameList() : m_nameInfoByName(new NameInfoVector()), m_nameInfoByIndex(new NameInfoVector()) {}

    UniqueNameList::~UniqueNameList()
    {
        delete m_nameInfoByIndex;
        delete m_nameInfoByName;
    }

    // The names are unique, so the original's equal_range is either empty (insert at the lower bound) or one element.
    int UniqueNameList::submitName(const SharedCrcLowerString &name)
    {
        NameInfoVector &byName = *m_nameInfoByName;
        NameInfoVector::iterator lower = std::lower_bound(byName.begin(), byName.end(), name,
            [](const std::shared_ptr<NameInfo> &element, const SharedCrcLowerString &key) { return *element->m_name < *key; });
        if (lower != byName.end() && !(*name < *(*lower)->m_name))
            return (*lower)->m_index;

        const int newIndex = static_cast<int>(byName.size());
        std::shared_ptr<NameInfo> info(new NameInfo(name, newIndex));
        byName.insert(lower, info);
        m_nameInfoByIndex->push_back(info);
        return newIndex;
    }

    bool UniqueNameList::findName(const CrcLowerString &name, int &index) const
    {
        const NameInfoVector &byName = *m_nameInfoByName;
        NameInfoVector::const_iterator lower = std::lower_bound(byName.begin(), byName.end(), &name,
            [](const std::shared_ptr<NameInfo> &element, const CrcLowerString *key) { return *element->m_name < *key; });
        if (lower == byName.end() || name < *(*lower)->m_name)
        {
            index = -1;
            return false;
        }
        index = (*lower)->m_index;
        return true;
    }

    int UniqueNameList::getUniqueNameCount() const { return static_cast<int>(m_nameInfoByIndex->size()); }

    // no range check in the original
    const CrcLowerString &UniqueNameList::getName(int index) const
    {
        if (index < 0 || index >= static_cast<int>(m_nameInfoByIndex->size()))
            dataFatal("UniqueNameList::getName(): index %d out of range [0, %d)", index, static_cast<int>(m_nameInfoByIndex->size()));
        return *(*m_nameInfoByIndex)[static_cast<size_t>(index)]->m_name;
    }

    void UniqueNameList::reset()
    {
        m_nameInfoByName->clear();
        m_nameInfoByIndex->clear();
    }
}
