// ClientWaypointObject.cpp -- see ClientWaypointObject.h.
#include "ClientWaypointObject.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "PerThreadData.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Location.h"
#include "ObjectExternals.h"
#include "ObjectTemplate.h"
#include "Random.h"
#include "StringId.h"
#include "SharedObjectTemplate.h"
#include "UnicodeUtils.h"
#include "Waypoint.h"
#include "WaypointData.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

namespace
{
    // The original calls the CRT _stricmp (C locale: 'A'..'Z' fold to 'a'..'z' before the comparison); only equality is used here
    bool equalsIgnoreCase(const char *a, const char *b)
    {
        for (;; ++a, ++b)
        {
            unsigned char ca = static_cast<unsigned char>(*a);
            unsigned char cb = static_cast<unsigned char>(*b);
            if (ca >= 'A' && ca <= 'Z')
                ca = static_cast<unsigned char>(ca + 0x20);
            if (cb >= 'A' && cb <= 'Z')
                cb = static_cast<unsigned char>(cb + 0x20);
            if (ca != cb)
                return false;
            if (ca == 0)
                return true;
        }
    }

    typedef std::vector<Watcher<ClientWaypointObject> > WaypointVector;
    typedef std::vector<ConstWatcher<ClientWaypointObject> > ConstWaypointVector;

    struct ColorEntry
    {
        ColorEntry() : templateName(), color(VectorArgb::solidWhite) {}
        std::string templateName;   // +0x1c of the map node: the world waypoint template of the colour
        VectorArgb color;           // +0x28: a, r, g, b of the columns 2 .. 5
    };

    // the process wide statics of the class (heap allocated: they outlive the exit chain like the original's globals)
    struct Statics
    {
        Statics() : installed(false), singleMode(false), tickInterval(1.0f), tickTime(0.0f) {}
        bool installed;
        bool singleMode;
        std::string defaultAppearance;
        std::map<std::string, std::string> planetAppearance;
        std::map<std::string, ColorEntry> colors;
        std::string emptyString;
        WaypointVector regular;
        ConstWaypointVector poi;
        WaypointVector active;
        WaypointVector saved;
        float tickInterval;
        float tickTime;
    };
    Statics &statics() { static Statics *const s = new Statics; return *s; }

    const char *const cs_planetTable = "datatables/player/waypoint_planets.iff";
    const char *const cs_colorTable = "datatables/player/waypoint_map.iff";
    const char *const cs_defaultWorldWaypoint = "object/waypoint/shared_world_waypoint.iff";
    const char *const cs_regularTemplate = "object/waypoint/shared_waypoint.iff";

    const std::string &emptySceneId()
    {
        static const std::string s;
        return s;
    }
    const std::string &defaultGetSceneId() { return emptySceneId(); }
    bool defaultFalse() { return false; }
    bool defaultTerrainHeight(const Vector &, float &) { return false; }
    void defaultConnect(void (*)())
    {
        ObjectExternals::unimplemented("ClientWaypointObject::install: the receiver of the CuiPreferences show group waypoints callback is not connected");
    }
    void defaultEmit(const ClientWaypointObject &) {}
    void defaultRequestWaypointAtObject(Object &, const NetworkId &)
    {
        ObjectExternals::unimplemented("ClientWaypointObject: the controller message 0x11c (MessageQueueNetworkId) that asks the server for a waypoint at an object has no sender bound");
    }

    ClientWaypointObject::Hooks &mutableHooks()
    {
        static ClientWaypointObject::Hooks *const h = new ClientWaypointObject::Hooks;
        return *h;
    }

    template <class V, class T> bool containsWatcher(const V &vector, const T *object)
    {
        for (typename V::const_iterator i = vector.begin(); i != vector.end(); ++i)
            if (i->getPointer() == object)
                return true;
        return false;
    }

    // std::remove of the watchers that point at the object, then erase: the dropped watchers are destroyed
    template <class V, class T> void removeWatchers(V &vector, const T *object)
    {
        typename V::iterator i = vector.begin();
        while (i != vector.end())
        {
            if (i->getPointer() == object)
                i = vector.erase(i);
            else
                ++i;
        }
    }

    // etc. return references into the table; the copies keep them valid after the table is closed
    bool isFiniteFloat(float v) { return v == v && std::fabs(v) <= 3.402823466e38f; }   // _isnan / finite test of the double

    Unicode::String widen(const std::string &s) { return Unicode::narrowToWide(s); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
ClientWaypointObject::Hooks::Hooks()
    : getNonInstanceSceneId(&defaultGetSceneId), getShowGroupWaypoints(&defaultFalse), isSpace(&defaultFalse), getTerrainHeight(&defaultTerrainHeight),
      connectShowGroupWaypoints(&defaultConnect), emitActivatedChanged(&defaultEmit), emitLocationChanged(&defaultEmit), emitColorChanged(&defaultEmit),
      requestWaypointAtObject(&defaultRequestWaypointAtObject)
{
}

ClientWaypointObject::Hooks &ClientWaypointObject::hooks() { return mutableHooks(); }
void ClientWaypointObject::resetHooks() { mutableHooks() = Hooks(); }

ClientWaypointObject::ClientWaypointObject(const SharedObjectTemplate *newTemplate)
    : IntangibleObject(newTemplate),
      m_waypointActive(false), m_cell(), m_location(), m_planetName(), m_regionName(), m_waypointVisible(true), m_waypointColor(), m_worldObject(),
      m_appearance(), m_description(), m_isPoi(false), m_isGroupWaypoint(false)
{
    addSharedVariable(m_location);          // +0x2d8
    addSharedVariable(m_waypointActive);    // +0x2a0
    addSharedVariable(m_cell);              // +0x2b8
    addSharedVariable(m_planetName);        // +0x304
    addSharedVariable(m_regionName);        // +0x330
    addSharedVariable(m_waypointVisible);   // +0x354
    addSharedVariable(m_waypointColor);     // +0x364

    m_waypointActive.setSourceObject(this);   // +0x2b4
    m_location.setSourceObject(this);         // +0x300
    m_planetName.setSourceObject(this);       // +0x32c
    m_waypointColor.setSourceObject(this);    // +0x38c

    if (getNetworkId() == NetworkId::cms_invalid)
        setNetworkId(getNextFakeNetworkId());

    // only the shared base template is a "regular" waypoint (_stricmp against "object/waypoint/shared_waypoint.iff", string)
    const char *const templateName = getTemplateName();
    if (templateName && equalsIgnoreCase(templateName, cs_regularTemplate))
        statics().regular.push_back(Watcher<ClientWaypointObject>(this));
}

ClientWaypointObject::~ClientWaypointObject()
{
    removeWatchers(statics().regular, this);
    removeWatchers(statics().poi, this);
    setWaypointActive(false);                  // the active list and the world object go with the variable callback
    removeWorldObject();
}

// ---- the tables ----------------------------------------------------------------------------------------------------------------------------------------
void ClientWaypointObject::install()
{
    Statics &s = statics();
    if (s.installed)
        return;
    s.installed = true;

    const bool tablesAvailable = DataTableManager::isInstalled();   // (the original always has it; a bare test host may not)
    if (DataTable *const planets = tablesAvailable ? DataTableManager::getTable(cs_planetTable, true) : nullptr)
    {
        const int rows = planets->getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const std::string planet = planets->getStringValue(0, row);
            const std::string appearance = std::string("appearance/") + planets->getStringValue(1, row);
            if (planet == "default")
                s.defaultAppearance = appearance;
            else
                s.planetAppearance.insert(std::make_pair(planet, appearance));                              // std::map::insert keeps an existing entry
        }
        DataTableManager::close(cs_planetTable);
    }
    else
        Warning("could not load data table [%s]", cs_planetTable);

    if (DataTable *const colors = tablesAvailable ? DataTableManager::getTable(cs_colorTable, true) : nullptr)
    {
        s.colors.clear();
        const int rows = colors->getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const std::string name = colors->getStringValue(0, row);
            ColorEntry &entry = s.colors[name];
            entry.templateName = colors->getStringValue(1, row);
            const float c2 = colors->getFloatValue(2, row);
            const float c3 = colors->getFloatValue(3, row);
            const float c4 = colors->getFloatValue(4, row);
            const float c5 = colors->getFloatValue(5, row);
            entry.color = VectorArgb(c2, c3, c4, c5);   // the four floats are stored in this order (+0x28 .. +0x34)
        }
        DataTableManager::close(cs_colorTable);
    }
    else
        Warning("could not load waypoint colormap [%s]", cs_colorTable);

    // on the "show group waypoints" callback (CuiPreferences::getShowGroupWaypointsCallback) with the receiver
    hooks().connectShowGroupWaypoints(&ClientWaypointObject::showGroupWaypointsChanged);
    if (PerThreadData::isThreadInstalled())   // (always true in the client; a bare test host has no exit chain)
        ExitChain::add(&ClientWaypointObject::remove, "ClientWaypointObject", 0, false);
}

void ClientWaypointObject::remove()
{
    Statics &s = statics();
    s.planetAppearance.clear();
    s.colors.clear();
    s.defaultAppearance.clear();
    s.installed = false;
}

bool ClientWaypointObject::isInstalled() { return statics().installed; }

// the receiver of the preference callback: every group waypoint follows the preference
void ClientWaypointObject::showGroupWaypointsChanged()
{
    const bool show = hooks().getShowGroupWaypoints();
    WaypointVector copy = statics().regular;
    for (WaypointVector::iterator i = copy.begin(); i != copy.end(); ++i)
    {
        ClientWaypointObject *const waypoint = i->getPointer();
        if (waypoint && waypoint->m_isGroupWaypoint)
            waypoint->setWaypointActive(show);
    }
}

const std::string &ClientWaypointObject::getPlanetAppearanceName(const std::string &planet)
{
    Statics &s = statics();
    if (!s.installed)
        install();
    const std::map<std::string, std::string>::const_iterator i = s.planetAppearance.find(planet);
    if (i == s.planetAppearance.end())
        return s.defaultAppearance;
    return i->second;
}

ClientWaypointObject *ClientWaypointObject::createWorldWaypoint(const std::string &color)
{
    Statics &s = statics();
    if (!s.installed)
        install();

    Object *object = nullptr;
    if (color.empty())
        object = ObjectTemplate::createObject(cs_defaultWorldWaypoint);
    else
    {
        const std::map<std::string, ColorEntry>::const_iterator i = s.colors.find(color);
        if (i != s.colors.end())
        {
            object = ObjectTemplate::createObject(i->second.templateName.c_str());
            if (!object)
                return nullptr;
        }
        else
        {
            Warning("Waypoint attempt to set invalid color [%s]", color.c_str());
            object = ObjectTemplate::createObject(cs_defaultWorldWaypoint);
        }
    }
    if (!object)
        return nullptr;
    ClientObject *const clientObject = object->asClientObject();
    if (clientObject)
        clientObject->endBaselines();   // slot 31 (+0x7c)
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(object);
    if (!waypoint)
    {
        Warning("Waypoint colour template for [%s] is not a waypoint object", color.c_str());
        delete object;
    }
    return waypoint;
}

const std::string &ClientWaypointObject::getRandomColorName()
{
    Statics &s = statics();
    if (!s.installed)
        install();
    const int count = static_cast<int>(s.colors.size());
    if (count != 0 && Random::random() % (count + 1) != 0)
    {
        int index = Random::random() % count;
        std::map<std::string, ColorEntry>::const_iterator i = s.colors.begin();
        while (index-- > 0)
            ++i;
        return i->first;
    }
    return s.emptyString;
}

// a name that contains the instance mark "_2" loses its last two characters
std::string ClientWaypointObject::getNonInstancePlanetName(const std::string &planet)
{
    if (std::strstr(planet.c_str(), "_2") != nullptr && planet.size() >= 2)
        return planet.substr(0, planet.size() - 2);
    return planet;
}

std::string ClientWaypointObject::getPlanetName() const
{
    return getNonInstancePlanetName(m_planetName.get());
}

// the attachment data (a WaypointDataBase) against this object.  The cell test is on the NetworkId at +0x2c8 (nonzero = inside a building: never equal), the x and z
// are float compared (a NaN is never equal), the planet is the scene id of the data (its crc looked up in the planet table) without the instance mark, and the
// name is only compared when the data has one.
bool ClientWaypointObject::matchesWaypointData(const WaypointDataBase &data) const
{
    if (m_cell.get().getValue() != 0)
        return false;
    const Vector &here = getLocation();
    const Vector &there = data.m_location.getCoordinates();
    if (here.x != there.x)
        return false;
    if (here.z != there.z)
        return false;
    if (getNonInstancePlanetName(std::string(data.m_location.getSceneId())) != getPlanetName())
        return false;
    if (!data.m_name.empty())
        return getLocalizedName() == data.m_name;
    return true;
}

VectorArgb ClientWaypointObject::getColorArgb(const std::string &colorName)
{
    Statics &s = statics();
    if (!s.installed)
        install();
    const std::map<std::string, ColorEntry>::const_iterator i = s.colors.find(colorName);
    if (i == s.colors.end())
        return VectorArgb::solidWhite;
    return i->second.color;
}

VectorArgb ClientWaypointObject::getColorArgb() const { return getColorArgb(m_waypointColor.get()); }

size_t ClientWaypointObject::getColorCount() { return statics().colors.size(); }

void ClientWaypointObject::getRandomColorChoices(std::vector<std::string> &out)
{
    out.clear();
    for (std::map<std::string, ColorEntry>::const_iterator i = statics().colors.begin(); i != statics().colors.end(); ++i)
        out.push_back(i->first);
}

// ---- the lists -----------------------------------------------------------------------------------------------------------------------------------------
void ClientWaypointObject::getActiveWaypoints(std::vector<ClientWaypointObject *> &out)
{
    out.clear();
    const WaypointVector &v = statics().active;
    for (WaypointVector::const_iterator i = v.begin(); i != v.end(); ++i)
        if (i->getPointer())
            out.push_back(i->getPointer());
}

void ClientWaypointObject::getActiveWaypointSlots(std::vector<ClientWaypointObject *> &out)
{
    out.clear();
    const WaypointVector &v = statics().active;
    for (WaypointVector::const_iterator i = v.begin(); i != v.end(); ++i)
        out.push_back(i->getPointer());
}

void ClientWaypointObject::getRegularWaypoints(std::vector<ClientWaypointObject *> &out)
{
    out.clear();
    const WaypointVector &v = statics().regular;
    for (WaypointVector::const_iterator i = v.begin(); i != v.end(); ++i)
        if (i->getPointer())
            out.push_back(i->getPointer());
}

void ClientWaypointObject::getPoiWaypoints(std::vector<const ClientWaypointObject *> &out)
{
    out.clear();
    const ConstWaypointVector &v = statics().poi;
    for (ConstWaypointVector::const_iterator i = v.begin(); i != v.end(); ++i)
        if (i->getPointer())
            out.push_back(i->getPointer());
}

size_t ClientWaypointObject::getRegularWaypointCount() { return statics().regular.size(); }
size_t ClientWaypointObject::getActiveWaypointCount() { return statics().active.size(); }
size_t ClientWaypointObject::getPoiWaypointCount() { return statics().poi.size(); }
size_t ClientWaypointObject::getSavedWaypointCount() { return statics().saved.size(); }

// ---- the single waypoint mode ----------------------------------------------------------------------------------------------------------------------------
namespace
{
    // the part after the check: `focus` null -> the first non group, non poi waypoint of the active list, else the last non group one
    void enforceSingleActive(ClientWaypointObject *focus)
    {
        Statics &s = statics();
        if (!s.singleMode || s.active.empty())
            return;
        if (!focus)
        {
            ClientWaypointObject *last = nullptr;
            for (WaypointVector::const_iterator i = s.active.begin(); i != s.active.end(); ++i)
            {
                ClientWaypointObject *const p = i->getPointer();
                if (p && !p->isGroupWaypoint())
                {
                    last = p;
                    if (!p->isPoi())
                    {
                        focus = p;
                        break;
                    }
                }
            }
            if (!focus)
                focus = last;
            if (!focus)
                return;
        }
        if (focus->isWaypointActive() && !focus->isGroupWaypoint())
        {
            const WaypointVector copy = s.active;   // the copy of the list: the callbacks edit the original
            for (WaypointVector::const_iterator i = copy.begin(); i != copy.end(); ++i)
            {
                ClientWaypointObject *const p = i->getPointer();
                if (p && p != focus && !p->isGroupWaypoint())
                    p->setWaypointActive(false);
            }
        }
    }
}

void ClientWaypointObject::setSingleWaypointMode(bool on, Object *selected, bool force)
{
    Statics &s = statics();
    if (s.singleMode == on && !force)
        return;
    s.singleMode = on;

    if (!on)
    {
        // the waypoints that were active when the mode was switched on and have been switched off since come back
        const WaypointVector copy = s.saved;
        for (WaypointVector::const_iterator i = copy.begin(); i != copy.end(); ++i)
        {
            ClientWaypointObject *const p = i->getPointer();
            if (p && !p->isWaypointActive())
                p->setWaypointActive(true);
        }
        s.saved.clear();
    }
    else
    {
        s.saved.clear();
        for (WaypointVector::const_iterator i = s.active.begin(); i != s.active.end(); ++i)
            if (i->getPointer())
                s.saved.push_back(Watcher<ClientWaypointObject>(i->getPointer()));
    }

    if (s.singleMode)
        enforceSingleActive(dynamic_cast<ClientWaypointObject *>(selected));
}

bool ClientWaypointObject::isSingleWaypointMode() { return statics().singleMode; }

void ClientWaypointObject::update(float elapsedTime)
{
    Statics &s = statics();
    s.tickTime += elapsedTime;
    if (s.tickInterval > s.tickTime)
        return;
    s.tickTime = 0.0f;

    // the active waypoints whose planet is not the current one are switched off
    std::vector<ClientWaypointObject *> others;
    for (WaypointVector::const_iterator i = s.active.begin(); i != s.active.end(); ++i)
    {
        ClientWaypointObject *const waypoint = i->getPointer();
        if (waypoint && waypoint->isWaypointActive() && waypoint->getPlanetName() != hooks().getNonInstanceSceneId())
            others.push_back(waypoint);
    }
    for (std::vector<ClientWaypointObject *>::iterator i = others.begin(); i != others.end(); ++i)
        (*i)->setWaypointActive(false);
}

// ---- the variable callbacks ----------------------------------------------------------------------------------------------------------------------------
void ClientWaypointObject::Callbacks::ActiveChange::modified(ClientWaypointObject &target, const bool &oldValue, const bool &value, bool) const
{
    Statics &s = statics();
    if (!value)
        removeWatchers(s.active, &target);
    else if (!containsWatcher(s.active, &target))
        s.active.push_back(Watcher<ClientWaypointObject>(&target));

    if (!oldValue)
    {
        if (value)
            target.createWorldObject();
    }
    else if (!value)
        target.removeWorldObject();

    enforceSingleActive(&target);
    hooks().emitActivatedChanged(target);
}

void ClientWaypointObject::Callbacks::LocationChange::modified(ClientWaypointObject &target, const Vector &, const Vector &, bool) const
{
    if (target.isWaypointActive())
    {
        target.removeWorldObject();
        target.createWorldObject();
    }
    hooks().emitLocationChanged(target);
}

// a waypoint without an appearance of its own shows the appearance of its planet
void ClientWaypointObject::Callbacks::PlanetChange::modified(ClientWaypointObject &target, const std::string &, const std::string &value, bool) const
{
    if (target.m_appearance.empty())
        target.setAppearanceByName(ClientWaypointObject::getPlanetAppearanceName(value).c_str());
}

void ClientWaypointObject::Callbacks::ColorChange::modified(ClientWaypointObject &target, const std::string &, const std::string &, bool) const
{
    if (target.isWaypointActive())
    {
        target.removeWorldObject();
        target.createWorldObject();
    }
    hooks().emitColorChanged(target);
}

// ---- the world object -----------------------------------------------------------------------------------------------------------------------------------
void ClientWaypointObject::removeWorldObject()
{
    ClientWaypointObject *const world = m_worldObject.getPointer();
    if (!world)
        return;
    world->removeFromWorld();   // slot 3 (+0xc)
    delete world;               // slot 0 (1)
    m_worldObject = static_cast<ClientWaypointObject *>(nullptr);
}

void ClientWaypointObject::createWorldObject()
{
    if (m_worldObject.getPointer())
        return;
    m_worldObject = createWorldWaypoint(m_waypointColor.get());
    ClientWaypointObject *const world = m_worldObject.getPointer();
    if (!world)
        return;

    // the world object shows the colour of this waypoint (the variable's set slot, +0x364 slot 7)
    if (world->m_waypointColor.get() != m_waypointColor.get())
        world->m_waypointColor.set(m_waypointColor.get());

    if (ClientObjectExternals::hooks().renderWorldAddObjectNotifications)
        ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*world);
    world->addToWorld();   // slot 2 (+8)

    Vector position = m_location.get();
    if (!isFiniteFloat(position.x) || !isFiniteFloat(position.y) || !isFiniteFloat(position.z))
        position = Vector(0.0f, 0.0f, 0.0f);
    if (!hooks().isSpace())
    {
        float height = position.y;
        if (hooks().getTerrainHeight(position, height))
            position.y = height;
    }
    if (const Object *const parent = world->getAttachedTo())
        world->setPosition_p(parent->rotateTranslate_w2o(position));
    else
        world->setPosition_p(position);
}

float ClientWaypointObject::alter(float time)
{
    const float result = ClientObject::alter(time);
    if (result == AlterResult::cms_kill)
        return AlterResult::cms_kill;
    if (!m_worldObject.getPointer() && isInWorld())
    {
        if (!hooks().isSpace())
        {
            const Vector here = getTransform_o2w().getPosition_p();
            float height = 0.0f;
            // x87: the height +- 0.1f (a float) is compared unrounded; the double sum of two floats is exact here
            const double y = static_cast<double>(here.y);
            if (hooks().getTerrainHeight(here, height) &&
                (y <= static_cast<double>(height) - static_cast<double>(0.1f) || static_cast<double>(height) + static_cast<double>(0.1f) <= y))
            {
                const Vector snapped(here.x, height, here.z);
                if (const Object *const parent = getAttachedTo())
                    setPosition_p(parent->rotateTranslate_w2o(snapped));
                else
                    setPosition_p(snapped);
            }
        }
    }
    return 0.0f;
}

// ---- state changes --------------------------------------------------------------------------------------------------------------------------------------
bool ClientWaypointObject::setWaypointActive(bool active)
{
    static const Unicode::String s_on = widen("on");
    static const Unicode::String s_off = widen("off");

    const Unicode::String *params;
    if (!active)
    {
        if (!m_waypointActive.get())
            return true;
        params = &s_off;
    }
    else
    {
        if (m_waypointActive.get())
            return true;
        if (getPlanetName() != hooks().getNonInstanceSceneId())   // only the waypoints of the current planet can be switched on
            return false;
        params = &s_on;
    }

    const NetworkId &id = getNetworkId();
    if (id != NetworkId::cms_invalid && !isFakeNetworkId(id) && !(ClientObjectExternals::hooks().getSinglePlayer && ClientObjectExternals::hooks().getSinglePlayer()) &&
        !m_isGroupWaypoint)
    {
        static uint32_t s_crc = 0;
        if (s_crc == 0)
            s_crc = Crc::normalizeAndCalculate("setWaypointActiveStatus");
        ClientObjectExternals::hooks().enqueueCommand(s_crc, id, *params);   // ClientCommandQueue::enqueueCommand
    }
    m_waypointActive.set(active);
    return true;
}

void ClientWaypointObject::setDescription(const StringId &description) { m_description = description; }

void ClientWaypointObject::assignWaypoint(const Waypoint &waypoint)
{
    if (waypoint.isActive() != m_waypointActive.get())
        m_waypointActive.set(waypoint.isActive());

    const Location &location = waypoint.getLocation();
    if (location.getCell() != m_cell.get())
        m_cell.set(location.getCell());

    const Vector &coordinates = location.getCoordinates();
    if (coordinates.x != m_location.get().x || coordinates.y != m_location.get().y || coordinates.z != m_location.get().z)
        m_location.set(coordinates);

    const std::string planet(location.getSceneId());
    if (planet != m_planetName.get())
        m_planetName.set(planet);

    const std::string &colorName = Waypoint::getColorNameById(waypoint.getColor());
    if (colorName != m_waypointColor.get())
        m_waypointColor.set(colorName);

    if (waypoint.getName().empty())
        setObjectName(widen("@planet_n:") + widen(getPlanetName()));
    else
        setObjectName(StringId::decodeString(waypoint.getName()));   // "@table:key" names are localized
}

// ---- creation --------------------------------------------------------------------------------------------------------------------------------------------
ClientWaypointObject *ClientWaypointObject::createClientWaypoint(const Unicode::String &name, const std::string &planet, const Vector &location, const std::string &color,
                                                                 bool active, const char *appearance, bool isPoi, bool isGroup)
{
    Object *const object = ObjectTemplate::createObject(cs_regularTemplate);
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(object);
    if (!waypoint)
    {
        Warning("Failed to create client waypoint");
        delete object;
        return nullptr;
    }
    waypoint->endBaselines();   // slot 31

    if (waypoint->m_cell.get() != NetworkId::cms_invalid)
        waypoint->m_cell.set(NetworkId::cms_invalid);

    const Vector &old = waypoint->m_location.get();
    if (old.x != location.x || old.y != location.y || old.z != location.z)
        waypoint->m_location.set(location);

    const std::string normalizedPlanet = getNonInstancePlanetName(planet);
    if (normalizedPlanet != waypoint->m_planetName.get())
        waypoint->m_planetName.set(normalizedPlanet);

    waypoint->setObjectName(StringId::decodeString(name));
    waypoint->setWaypointActive(active);

    if (color != waypoint->m_waypointColor.get())
        waypoint->m_waypointColor.set(color);

    if (appearance)
        waypoint->m_appearance = appearance;
    if (!waypoint->m_appearance.empty())
        waypoint->setAppearanceByName(waypoint->m_appearance.c_str());

    waypoint->m_isPoi = isPoi;
    if (waypoint->m_isPoi)
    {
        removeWatchers(statics().regular, waypoint);
        statics().poi.push_back(ConstWatcher<ClientWaypointObject>(waypoint));
    }
    waypoint->m_isGroupWaypoint = isGroup;
    waypoint->setVolumeClientSideOnly(0);
    return waypoint;
}

ClientWaypointObject *ClientWaypointObject::createClientWaypoint(const Waypoint &waypoint, bool isGroup)
{
    const Location &location = waypoint.getLocation();
    const Vector position(location.getCoordinates().x, location.getCoordinates().y, location.getCoordinates().z);

    Unicode::String name;
    if (waypoint.getName().empty())
    {
        // an unnamed waypoint is named after its planet: @planet_n:<planet>
        const char *const planetName = Location::getSceneNameByCrc(location.getSceneIdCrc());
        if (planetName && planetName[0] != '\0')
            name = StringId("planet_n", planetName).localize();
    }
    else
        name = waypoint.getName();

    bool active = waypoint.isActive();
    if (active && isGroup && !hooks().getShowGroupWaypoints())
        active = false;

    ClientWaypointObject *const result = createClientWaypoint(name, std::string(location.getSceneId()), position, Waypoint::getColorNameById(waypoint.getColor()), active,
                                                              nullptr, false, isGroup);
    if (result)
        result->setNetworkId(waypoint.getNetworkId());
    return result;
}

ClientWaypointObject *ClientWaypointObject::createWaypointForObject(ClientObject &object)
{
    const std::string color = getRandomColorName();
    const Vector position = object.findPosition_w();
    const Unicode::String name = object.getLocalizedName();
    // a waypoint made for an object is switched on, has no appearance of its own, is no poi and no group
    // waypoint
    ClientWaypointObject *const waypoint = createClientWaypoint(name, hooks().getNonInstanceSceneId(), position, color, true, nullptr, false, false);
    if (!waypoint)
    {
        Warning("Failed to create client waypoint");
        return nullptr;
    }

    const CellProperty *const cell = object.getParentCell();
    NetworkId cellId = NetworkId::cms_invalid;
    if (cell)
        cellId = cell->getOwner().getNetworkId();
    if (cellId != waypoint->m_cell.get())
        waypoint->m_cell.set(cellId);
    waypoint->setObjectNameStringId(object.getObjectNameStringId());
    return waypoint;
}

// ---- the requests ----------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    CreatureObject *playerCreature()
    {
        if (!ClientObjectExternals::hooks().getPlayer)
            return nullptr;
        return dynamic_cast<CreatureObject *>(ClientObjectExternals::hooks().getPlayer());
    }
    bool singlePlayer() { return ClientObjectExternals::hooks().getSinglePlayer && ClientObjectExternals::hooks().getSinglePlayer(); }
}

void ClientWaypointObject::requestWaypointForObject(Object &object)
{
    CreatureObject *const player = playerCreature();
    if (!player)
        return;
    if (!singlePlayer())
    {
        // the player's controller (+0x2c) gets the message 0x11c with the id of the object, flags 0x83
        if (hooks().requestWaypointAtObject)
            hooks().requestWaypointAtObject(*player, object.getNetworkId());
        return;
    }
    ClientObject *const datapad = player->getDatapad();
    if (!datapad)
    {
        Warning("No client datapad");
        return;
    }
    ClientObject *const clientObject = object.asClientObject();
    if (!clientObject)
        return;
    if (ClientWaypointObject *const waypoint = createWaypointForObject(*clientObject))
        ContainerInterface::transferItemToVolumeContainer(*datapad, *waypoint);
}

// the name and position of an attached waypoint
void ClientWaypointObject::requestWaypoint(const WaypointDataBase &data)
{
    requestWaypoint(data.m_name, std::string(data.m_location.getSceneId()), data.m_location.getCoordinates());
}

void ClientWaypointObject::requestWaypoint(const Unicode::String &name, const Vector &position)
{
    requestWaypoint(name, hooks().getNonInstanceSceneId(), position);
}

void ClientWaypointObject::requestWaypoint(const Unicode::String &name, const std::string &planet, const Vector &position)
{
    CreatureObject *const player = playerCreature();
    if (!player)
        return;
    if (planet.empty())
    {
        Warning("Waypoint::requestWaypoint with empty planet name");
        return;
    }
    if (!singlePlayer())
    {
        static uint32_t s_crc = 0;
        if (s_crc == 0)
            s_crc = Crc::normalizeAndCalculate("requestWaypointAtPosition");
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%s %f %f %f ", planet.c_str(), static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z));
        Unicode::String params = widen(buffer);
        params += name;
        ClientObjectExternals::hooks().enqueueCommand(s_crc, NetworkId::cms_invalid, params);
        return;
    }

    ClientObject *const datapad = player->getDatapad();
    if (!datapad)
    {
        Warning("No client datapad");
        return;
    }
    const std::string color = getRandomColorName();
    // the pushes: active 1, appearance 0, poi 0, group 0, and the planet is the current one, not the argument
    if (ClientWaypointObject *const waypoint = createClientWaypoint(name, hooks().getNonInstanceSceneId(), position, color, true, nullptr, false, false))
        ContainerInterface::transferItemToVolumeContainer(*datapad, *waypoint);
}
