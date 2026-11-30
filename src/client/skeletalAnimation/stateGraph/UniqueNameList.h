// UniqueNameList.h -- sharedUtility UniqueNameList: a set of unique case-insensitive names with a stable integer index each.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_UNIQUENAMELIST_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_UNIQUENAMELIST_H

#include "CrcStrings.h"

#include <memory>
#include <vector>

namespace StateGraph
{
    class UniqueNameList
    {
    public:
        typedef std::shared_ptr<CrcLowerString> SharedCrcLowerString;

        UniqueNameList();
        ~UniqueNameList();

        int                   submitName(const SharedCrcLowerString &name);
        bool                  findName(const CrcLowerString &name, int &index) const;
        int                   getUniqueNameCount() const;
        const CrcLowerString &getName(int index) const;
        void                  reset();

    private:
        struct NameInfo;
        typedef std::vector<std::shared_ptr<NameInfo>> NameInfoVector;

        UniqueNameList(const UniqueNameList &);
        UniqueNameList &operator=(const UniqueNameList &);

        NameInfoVector *m_nameInfoByName;
        NameInfoVector *m_nameInfoByIndex;
    };
}

#endif
