// LessPointerComparator.h -- the ordering of the engine's std::map<const CrcString *, ...> name lists: compare the pointed-to objects.
//
#ifndef SWG_SHARED_FOUNDATION_LESSPOINTERCOMPARATOR_H
#define SWG_SHARED_FOUNDATION_LESSPOINTERCOMPARATOR_H

struct LessPointerComparator
{
    template <typename T>
    bool operator()(const T *lhs, const T *rhs) const { return *lhs < *rhs; }
};

#endif
