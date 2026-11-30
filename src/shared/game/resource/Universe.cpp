// Universe.cpp -- see Universe.h.
#include "Universe.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "ResourceClassObject.h"

Universe *Universe::ms_theInstance = 0;
bool Universe::ms_installed = false;

Universe::Universe() : m_resourceClassNameMap(new ResourceClassNameMap), m_resourceTreeRoot(0)
{
}

Universe::~Universe()
{
    // loop..: for every node, if (value) (*value->vtbl[0])(1) i.e. delete value
    for (ResourceClassNameMap::iterator i = m_resourceClassNameMap->begin(); i != m_resourceClassNameMap->end(); ++i)
        delete i->second;
    delete m_resourceClassNameMap;
    m_resourceClassNameMap = 0;
    m_resourceTreeRoot = 0;
}

void Universe::installDerived(Universe *derivedInstance)
{
    ms_theInstance = derivedInstance;
    ms_installed = true;
    ExitChain::add(&Universe::remove, "Universe::remove");
}

void Universe::remove()
{
    if (ms_theInstance)
        delete ms_theInstance;
    ms_theInstance = 0;
}

Universe &Universe::getInstance()
{
    if (!ms_theInstance)
        Fatal("Universe::getInstance: no Universe installed");
    return *ms_theInstance;
}

ResourceClassObject *Universe::getResourceClassByName(const std::string &name) const
{
    ResourceClassNameMap::const_iterator i = m_resourceClassNameMap->find(name);
    if (i == m_resourceClassNameMap->end())
        return 0;
    return i->second;
}

void Universe::registerResourceClassObject(ResourceClassObject &resourceClass)
{
    if (resourceClass.getParent() == 0)
        m_resourceTreeRoot = &resourceClass;
    // map::operator[] only creates an entry when the key is not present; the stored pointer is then assigned.
    // In the original the assignment runs only on the not-found path.
    ResourceClassNameMap::iterator i = m_resourceClassNameMap->find(resourceClass.getResourceClassName());
    if (i == m_resourceClassNameMap->end())
        (*m_resourceClassNameMap)[resourceClass.getResourceClassName()] = &resourceClass;
}

bool Universe::derivesFromResource(const std::string &base, const std::string &leaf) const
{
    const ResourceClassObject *const baseClass = getResourceClassByName(base);
    const ResourceClassObject *leafClass = getResourceClassByName(leaf);

    if (!baseClass)
        Warning("Universe::derivesFromResource base class [%s] unknown", base.c_str());
    if (!leafClass)
        Warning("Universe::derivesFromResource leaf class [%s] unknown", leaf.c_str());

    if (baseClass)
    {
        for (; leafClass; leafClass = leafClass->getParent())
            if (leafClass == baseClass)
                return true;
    }
    return false;
}
