// IntangibleObject.cpp -- see IntangibleObject.h.
#include "IntangibleObject.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingExternals.h"
#include "SharedObjectTemplate.h"

namespace
{
    const char *const s_flattenedTheaterLayer = "terrain/poi_small.lay";     // the std::string made by the static initialiser
}

IntangibleObject::IntangibleObject(const SharedObjectTemplate *newTemplate)
    : ClientObject(newTemplate, ClientObjectExternals::hooks().getIntangibleNotification()),
      m_count(0)
{
    addSharedVariable(m_count);   // +0x288
    if (newTemplate)
    {
        const std::string &appearanceName = newTemplate->getAppearanceFilename();
        if (!appearanceName.empty())
            setAppearance(AppearanceTemplateList::createAppearance(appearanceName.c_str()));
    }
}

IntangibleObject::~IntangibleObject() {}

void IntangibleObject::makeFlattenedTheater()
{
    if (TerrainLayerBase *const layer = CreatureBuildingExternals::hooks().findTerrainLayer(s_flattenedTheaterLayer))
        setLayer(layer);
}

void IntangibleObject::setCount(int count)
{
    if (count != m_count.get())
        m_count.set(count);
}
