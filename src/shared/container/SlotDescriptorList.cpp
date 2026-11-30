// SlotDescriptorList.cpp -- see SlotDescriptorList.h.
#include "SlotDescriptorList.h"
#include "IffSource.h"
#include "UtilityDiag.h"
#include <map>

namespace
{
    bool s_installed = false;
    std::map<CrcName, SlotDescriptor *> *s_descriptors = nullptr;
}

void SlotDescriptorList::install()
{
    s_descriptors = new std::map<CrcName, SlotDescriptor *>();
    s_installed = true;
}

bool SlotDescriptorList::isInstalled() { return s_installed; }

void SlotDescriptorList::remove()
{
    if (!s_descriptors) return;
    // descriptors still referenced at shutdown are leaked by the original; the reconstruction frees them
    for (std::map<CrcName, SlotDescriptor *>::iterator i = s_descriptors->begin(); i != s_descriptors->end(); ++i)
        delete i->second;
    delete s_descriptors;
    s_descriptors = nullptr;
    s_installed = false;
}

size_t SlotDescriptorList::getCachedCount() { return s_descriptors ? s_descriptors->size() : 0; }

const SlotDescriptor *SlotDescriptorList::fetch(const CrcName &filename)
{
    if (!s_installed)
        UtilityDiag::fatal("SlotDescriptorList not installed");
    SlotDescriptor *result = nullptr;
    std::map<CrcName, SlotDescriptor *>::iterator i = s_descriptors->find(filename);
    if (i != s_descriptors->end())
    {
        result = i->second;
    }
    else
    {
        if (!IffSource::exists(filename.getString()))
        {
            UtilityDiag::warning("specified SlotDescriptor file [%s] does not exist", filename.getString());
            return nullptr;
        }
        Iff iff;
        IffSource::open(filename.getString(), iff, false);
        result = new SlotDescriptor(iff, filename);
        (*s_descriptors)[result->getName()] = result;
    }
    result->fetch();
    return result;
}

const SlotDescriptor *SlotDescriptorList::fetch(const std::string &filename)
{
    return fetch(CrcName(filename.c_str(), true));
}

void SlotDescriptorList::stopTracking(const SlotDescriptor &descriptor)
{
    if (!s_descriptors) return;
    std::map<CrcName, SlotDescriptor *>::iterator i = s_descriptors->find(descriptor.getName());
    if (i != s_descriptors->end() && i->second == &descriptor)
        s_descriptors->erase(i);
}
