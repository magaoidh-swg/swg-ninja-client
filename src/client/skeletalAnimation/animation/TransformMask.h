// TransformMask.h -- a reference counted set of transform names (the "in group") plus TransformMaskList, the cache of named masks.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_TRANSFORMMASK_H
#define SWG_CLIENT_SKELETALANIMATION_TRANSFORMMASK_H

#include "AnimationVariantsCommon.h"
#include <set>
#include <vector>

class TransformMask
{
public:
    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }
    const CrcLowerString &getName() const { return *m_name; }
    int  getInGroupTransformCount() const { return static_cast<int>(m_inGroupTransformNames->size()); }
    const CrcString &getInGroupTransformName(int index) const;
    bool isTransformWithinInGroup(const CrcString &transformName) const;
    void write(IffWriter &iff) const;
    void fillTransformPriorityVector(const TransformNameMap &transformNameMap, int inGroupPriority, int outGroupPriority, std::vector<int> &priorityLookupVector) const;

    TransformMask();
    void addInGroupTransformName(const CrcString &transformName);

    TransformMask(const char *name, Iff &iff);                                      // public so that tests can build masks; the list is the normal owner

private:
    ~TransformMask();
    void load_0000(Iff &iff);

    TransformMask(const TransformMask &);
    TransformMask &operator=(const TransformMask &);

    typedef std::set<PersistentCrcString, AnimationVariants::CrcStringLess> NameSet;

    mutable int      m_referenceCount;      // +0
    CrcLowerString  *m_name;                // +4
    NameSet         *m_inGroupTransformNames;   // +8
};

class TransformMaskList
{
public:
    static void install();
    static void remove();                                                           // ExitChain
    static bool isInstalled();
    static const TransformMask *fetch(const CrcString &pathName);
    static void stopTracking(const TransformMask &mask);
    static size_t getNamedMaskCount();
};

#endif
