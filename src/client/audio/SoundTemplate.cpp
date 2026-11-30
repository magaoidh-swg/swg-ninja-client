// SoundTemplate.cpp -- see SoundTemplate.h.
#include "SoundTemplate.h"

#include <climits>

namespace
{
    int s_memoryLimit = INT_MAX;    // MemoryManager::getLimit: no limit in the reconstruction
}

void SoundTemplate::setMemoryLimit(int megabytes) { s_memoryLimit = megabytes; }
int  SoundTemplate::getMemoryLimit() { return s_memoryLimit; }

// anonymous template (name := ""): named
SoundTemplate::SoundTemplate()
    : m_samplePathList(new StringList)
    , m_referenceCount(0)
    , m_crcName()
{
}

SoundTemplate::SoundTemplate(const char *name)
    : m_samplePathList(new StringList)
    , m_referenceCount(0)
    , m_crcName(name, true)          // this+0xc, name, applyNormalize = 1
{
}

// clearSampleList (releases every cache reference), then frees the list
SoundTemplate::~SoundTemplate()
{
    clearSampleList();
    delete m_samplePathList;
    m_samplePathList = nullptr;
}

bool SoundTemplate::operator==(const SoundTemplate &rhs) const
{
    if (this == &rhs)
        return true;
    if (!(m_crcName == rhs.m_crcName))
        return false;
    // vector<CrcString const *> equality: same size and every pointer identical
    return *m_samplePathList == *rhs.m_samplePathList;
}

// `!(vtable[1](rhs))`
bool SoundTemplate::operator!=(const SoundTemplate &rhs) const
{
    return !(*this == rhs);
}

// Audio::decreaseReferenceCount for every non-null entry, then the list is emptied
void SoundTemplate::clearSampleList()
{
    for (StringList::const_iterator it = m_samplePathList->begin(); it != m_samplePathList->end(); ++it)
    {
        if (*it != nullptr)
            Audio::decreaseReferenceCount(**it);
    }
    m_samplePathList->clear();
}

void SoundTemplate::addSample(const char *path, bool forceCacheSample)
{
    const int limit = s_memoryLimit;
    const size_t size = m_samplePathList->size();
    // Skipped (returns without adding) iff  limit < 375 && (limit > 259 || size > 1) && (limit > 374 || size > 2) && !toolApplication
    // constants 0x177 / 0x103 / 0x176.  The tool-application flag is.
    const bool skip = (limit < 0x177) && (limit > 0x103 || size > 1) && (limit > 0x176 || size > 2) && !Audio::isToolApplication();
    if (skip)
        return;

    // cacheSample := forceCacheSample || getSampleSize(path) <= getMaxCached2dSampleSize
    bool cacheSample = true;
    if (!forceCacheSample)
        cacheSample = Audio::getSampleSize(path) <= Audio::getMaxCached2dSampleSize();

    const CrcString *crc = Audio::increaseReferenceCount(path, cacheSample);
    if (crc != nullptr)
        m_samplePathList->push_back(crc);
}
