// ExtentList.h -- abstract factory / reference-counting cache front end for extents (create-by-tag bindings).
#ifndef SWG_SHARED_COLLISION_EXTENTLIST_H
#define SWG_SHARED_COLLISION_EXTENTLIST_H

#include "Tag.h"

class Extent;
class Iff;

class ExtentList
{
public:
    typedef Extent *(*CreateFunction)(Iff &iff);

    static void install();
    static void remove();
    static bool isInstalled();

    static void assignBinding(Tag tag, CreateFunction createFunction);
    static void removeBinding(Tag tag);

    static Extent *nullFactory(Iff &iff);

    static const Extent *fetch(const Extent *extent);
    static const Extent *fetch(Iff &iff);
    static Extent *create(Iff &iff);

    static void release(const Extent *extent);
};

#endif
