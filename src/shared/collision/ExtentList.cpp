// ExtentList.cpp -- see ExtentList.h.
#include "ExtentList.h"

#include "BoxExtent.h"
#include "CollisionIff.h"
#include "ComponentExtent.h"
#include "CylinderExtent.h"
#include "DetailExtent.h"
#include "MeshExtent.h"
#include "ExitChain.h"
#include "Extent.h"

#include <map>

namespace
{
    const Tag TAG_NULL = TAG(N, U, L, L);

    bool s_installed = false;
    std::map<Tag, ExtentList::CreateFunction> *s_bindings = nullptr;
}

void ExtentList::install()
{
    s_installed = true;
    s_bindings = new std::map<Tag, CreateFunction>();
    ExitChain::add(ExtentList::remove, "ExtentList::remove", 0, false);

    Extent::install();
    BoxExtent::install();
    CylinderExtent::install();
    ComponentExtent::install();
    DetailExtent::install();
    MeshExtent::install();

    assignBinding(TAG_NULL, ExtentList::nullFactory);
}

// exit chain callback: destroys the binding map
void ExtentList::remove()
{
    delete s_bindings;
    s_bindings = nullptr;
    s_installed = false;
}

bool ExtentList::isInstalled()
{
    return s_installed;
}

// replaces the function of an existing tag, otherwise inserts
void ExtentList::assignBinding(Tag tag, CreateFunction createFunction)
{
    (*s_bindings)[tag] = createFunction;
}

// erases every node whose key equals the tag
void ExtentList::removeBinding(Tag tag)
{
    s_bindings->erase(tag);
}

// FORM NULL carries no data: it is skipped and no extent exists
Extent *ExtentList::nullFactory(Iff &iff)
{
    iff.getCurrentName();
    CollisionIff::goForward(iff);
    return nullptr;
}

Extent *ExtentList::create(Iff &iff)
{
    if (iff.atEndOfForm())
        return nullptr;
    const Tag tag = iff.getCurrentName();
    const std::map<Tag, CreateFunction>::const_iterator it = s_bindings->find(tag);
    if (it == s_bindings->end())
        return nullptr;
    return it->second(iff);
}

const Extent *ExtentList::fetch(const Extent *extent)
{
    if (extent)
        extent->incrementReference();
    return extent;
}

const Extent *ExtentList::fetch(Iff &iff)
{
    Extent *extent = create(iff);
    if (extent)
        return fetch(extent);
    return nullptr;
}

// deletes the extent when the count drops below one
void ExtentList::release(const Extent *extent)
{
    if (extent && extent->decrementReference() < 1)
        delete const_cast<Extent *>(extent);
}
