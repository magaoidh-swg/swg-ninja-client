// PortalPropertyTemplateList.cpp -- see PortalPropertyTemplateList.h.
#include "PortalPropertyTemplateList.h"

#include "CrcString.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "PortalPropertyTemplate.h"

#include <map>

namespace
{
    struct NameLess
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }
    };

    typedef std::map<const CrcString *, PortalPropertyTemplate *, NameLess> Registry;

    Registry &registry()
    {
        static Registry s_registry;
        return s_registry;
    }
}

PortalPropertyTemplate *PortalPropertyTemplateList::fetch(const CrcString &name)
{
    Registry &r = registry();
    Registry::iterator i = r.find(&name);
    if (i != r.end())
    {
        i->second->fetch();
        return i->second;
    }

    Iff iff;
    IffSource::open(name.getString(), iff, false);   // Fatal when the file does not exist
    PortalPropertyTemplate *const created = new PortalPropertyTemplate(name, iff);
    r.insert(Registry::value_type(&created->getCrcString(), created));
    created->fetch();
    return created;
}

void PortalPropertyTemplateList::deregister(const PortalPropertyTemplate &portalPropertyTemplate)
{
    Registry &r = registry();
    Registry::iterator i = r.find(&portalPropertyTemplate.getCrcString());
    if (i != r.end() && i->second == &portalPropertyTemplate)
        r.erase(i);
}

int PortalPropertyTemplateList::getCount() { return static_cast<int>(registry().size()); }
