// ClientInteriorPreloadManager.cpp -- see ClientInteriorPreloadManager.h.
#include "ClientInteriorPreloadManager.h"

#include "CrcStrings.h"
#include "InteriorLayoutReaderWriter.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"

ClientInteriorPreloadManager::ClientInteriorPreloadManager(InteriorLayoutReaderWriter *interiorLayoutReader) : m_preloadObjectTemplateList()
{
    if (!interiorLayoutReader)
        return;

    std::vector<const CrcString *> objectTemplateNames;
    interiorLayoutReader->getObjectTemplateNames(objectTemplateNames);
    for (size_t i = 0; i < objectTemplateNames.size(); ++i)
    {
        const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(objectTemplateNames[i]->getString());
        if (objectTemplate)
        {
            objectTemplate->preloadAssets();                                             // vtable slot 3
            m_preloadObjectTemplateList.push_back(objectTemplate);
        }
    }
}

ClientInteriorPreloadManager::~ClientInteriorPreloadManager()
{
    for (size_t i = 0; i < m_preloadObjectTemplateList.size(); ++i)
        m_preloadObjectTemplateList[i]->releaseReference();                              // vtable slot 2
    m_preloadObjectTemplateList.clear();
}
