// ArrangementDescriptorList.cpp -- see ArrangementDescriptorList.h.
#include "ArrangementDescriptorList.h"
#include "IffSource.h"
#include "UtilityDiag.h"
#include <map>

namespace
{
    bool s_installed = false;
    std::map<CrcName, ArrangementDescriptor *> *s_descriptors = nullptr;
}

const CrcName &ArrangementDescriptorList::getDefaultFilename()
{
    static const CrcName s_default("arrangement/arrangement_none.iff", true);   // string
    return s_default;
}

void ArrangementDescriptorList::install()
{
    s_descriptors = new std::map<CrcName, ArrangementDescriptor *>();
    s_installed = true;
}

bool ArrangementDescriptorList::isInstalled() { return s_installed; }

void ArrangementDescriptorList::remove()
{
    if (!s_descriptors) return;
    for (std::map<CrcName, ArrangementDescriptor *>::iterator i = s_descriptors->begin(); i != s_descriptors->end(); ++i)
        delete i->second;
    delete s_descriptors;
    s_descriptors = nullptr;
    s_installed = false;
}

size_t ArrangementDescriptorList::getCachedCount() { return s_descriptors ? s_descriptors->size() : 0; }

const ArrangementDescriptor *ArrangementDescriptorList::fetch(const CrcName &filename)
{
    if (!s_installed)
        UtilityDiag::fatal("ArrangementDescriptorList not installed");
    ArrangementDescriptor *result = nullptr;
    std::map<CrcName, ArrangementDescriptor *>::iterator i = s_descriptors->find(filename);
    if (i != s_descriptors->end())
    {
        result = i->second;
    }
    else
    {
        Iff iff;
        if (!IffSource::open(filename.getString(), iff, true))
        {
            if (filename != getDefaultFilename())
            {
                UtilityDiag::warning("ArrangementDescriptor file [%s] does not exist, using default", filename.getString());
                return fetch(getDefaultFilename());
            }
            UtilityDiag::warning("default ArrangementDescriptor [%s] could not be loaded, returning NULL ArrangementDescriptor", filename.getString());
            return nullptr;
        }
        result = new ArrangementDescriptor(iff, filename);
        (*s_descriptors)[result->getName()] = result;
    }
    result->fetch();
    return result;
}

const ArrangementDescriptor *ArrangementDescriptorList::fetch(const std::string &filename)
{
    return fetch(CrcName(filename.c_str(), true));
}

void ArrangementDescriptorList::stopTracking(const ArrangementDescriptor &descriptor)
{
    if (!s_descriptors) return;
    std::map<CrcName, ArrangementDescriptor *>::iterator i = s_descriptors->find(descriptor.getName());
    if (i != s_descriptors->end() && i->second == &descriptor)
        s_descriptors->erase(i);
}
