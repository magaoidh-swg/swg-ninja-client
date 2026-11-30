// DataResource.cpp -- see DataResource.h.
#include "DataResource.h"
#include "ObjectTemplateSupport.h"

// PersistentCrcString(name, normalize=true); refCount = 0
DataResource::DataResource(const char *name)
: m_name(ObjectTemplateSupport::normalizeCrcString(name)),
  m_crc(ObjectTemplateSupport::calculateCrc(m_name.c_str())),
  m_refCount(0)
{
}

DataResource::~DataResource()
{
}

void DataResource::addReference() const
{
    ++m_refCount;
}

void DataResource::releaseReference() const
{
    if (m_refCount > 0 && --m_refCount == 0)
        release();
}

void DataResource::preloadAssets() const
{
}

void DataResource::garbageCollect() const
{
}
