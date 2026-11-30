#include "PlanetInfoManagerClient.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "RotationDynamics.h"
#include "TangibleObject.h"
#include "Vector.h"
#include <map>

namespace
{
    std::map<std::string, PlanetInfoClient> s_planets;
    bool s_loaded = false;
    void load()
    {
        if (s_loaded) return;
        DataTable *const table = DataTableManager::getTable("datatables/creation/planet_info.iff", true);
        if (!table)
            Warning("Data file %s not available.", "datatables/creation/planet_info.iff");
        else
            for (int row = 0; row < table->getNumRows(); ++row)
            {
                PlanetInfoClient info;
                info.name = table->getStringValue(0, row);
                info.objectTemplate = table->getStringValue(1, row);
                // Original x87 multiplies by these two float constants before store.
                info.pitchRadians = static_cast<float>(static_cast<double>(table->getFloatValue(2, row)) * 3.1415927f * 0.0055555557f);
                info.appearanceRotationPeriod = table->getFloatValue(3, row);
                info.appearanceRadius = table->getFloatValue(4, row);
                info.mapTexturePath = table->getStringValue(5, row);
                s_planets.insert(std::make_pair(info.name, info));
            }
        s_loaded = true;
    }
}
const PlanetInfoClient *PlanetInfoManagerClient::findInfoForPlanet(const std::string &name)
{
    load();
    const auto found = s_planets.find(name);
    return found == s_planets.end() ? nullptr : &found->second;
}
std::string PlanetInfoManagerClient::findMapTexturePathForPlanet(const std::string &name)
{
    const PlanetInfoClient *const info = findInfoForPlanet(name);
    return info ? info->mapTexturePath : std::string();
}
TangibleObject *PlanetInfoManagerClient::createObjectForPlanet(const std::string &name, bool dummyOnFailure)
{
    TangibleObject *object = nullptr;
    const PlanetInfoClient *const info = findInfoForPlanet(name);
    if (info)
    {
        Object *const created = ObjectTemplateList::createObject(info->objectTemplate);
        object = dynamic_cast<TangibleObject *>(created);
        if (!object)
        {
            delete created;
            Warning("createObjectForPlanet Unable to load planet [%s] for [%s]", info->objectTemplate.c_str(), name.c_str());
        }
        else
        {
            if (info->pitchRadians != 0.0f) object->pitch_o(info->pitchRadians);
            const float rotations = info->appearanceRotationPeriod != 0.0f ? 1.0f / info->appearanceRotationPeriod : 0.0f;
            RotationDynamics *const dynamics = new RotationDynamics(object, Vector(-rotations, 0.0f, 0.0f));
            object->setDynamics(dynamics);
            object->setScale(Vector::xyz111 * info->appearanceRadius);
            dynamics->setState(true);
        }
    }
    else Warning("createObjectForPlanet Unable to find planet info for [%s]", name.c_str());
    if (!object && dummyOnFailure)
    {
        Object *const created = ObjectTemplateList::createObject("object/tangible/ui/shared_ui_planet_corellia.iff");
        object = dynamic_cast<TangibleObject *>(created);
        if (!object) delete created;
    }
    if (object)
    {
        object->setDebugName(name.c_str());
        object->endBaselines();
    }
    return object;
}
void PlanetInfoManagerClient::reset()
{
    s_planets.clear();
    s_loaded = false;
}
