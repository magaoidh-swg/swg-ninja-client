// ObjectAttributeManager.cpp -- see ObjectAttributeManager.h.
#include "ObjectAttributeManager.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ClientMissionObject.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTextManager.h"
#include "ClientWaypointObject.h"
#include "Colors.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "DatapadExternals.h"
#include "GameMessages.h"
#include "GameObjectTypes.h"
#include "NetworkIdManager.h"
#include "PlayerObject.h"
#include "SharedObjectAttributes.h"
#include "SharedStringIds.h"
#include "StringId.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

#ifdef _MSC_VER
#define SWG_STRICMP _stricmp
#else
#define SWG_STRICMP strcasecmp
#endif

namespace
{
    typedef ObjectAttributeManager::AttributeVector AttributeVector;
    typedef ObjectAttributeManager::AttributePair AttributePair;

    struct AttributeInfo
    {
        AttributeVector attribs;   // +0x18
        int frame;                 // +0x24
        AttributeInfo() : attribs(), frame(0) {}
    };

    bool s_installed = false;
    std::map<NetworkId, AttributeInfo> s_attribs;
    std::set<NetworkId> s_requestSet;
    std::vector<std::string> s_minimalAttributeNames;
    std::vector<std::string> s_minimalCategoryNames;
    ObjectAttributeManager::AttributesChangedTransceiver s_attributesChanged;

    // the colour / indent control strings of the examine text
    const Unicode::String keyColor = Unicode::narrowToWide("\\#pcontrast1 ");
    const Unicode::String categoryColor = Unicode::narrowToWide("\\#pcontrast2 ");
    const Unicode::String indent = Unicode::narrowToWide(":   \\>072\\#.");
    const Unicode::String unindent = Unicode::narrowToWide("\\>000\n");
    const Unicode::String category_indent = Unicode::narrowToWide(":   \\>104\\#.");
    const Unicode::String category_preindent = Unicode::narrowToWide("\\>024");

    // the display name of a key (or category) appended to `out`
    void appendDisplayKey(const std::string &key, Unicode::String &out)
    {
        if (key[0] == '@')
        {
            const Unicode::String lowered = Unicode::toLower(Unicode::narrowToWide(key));
            out.append(StringId::decodeString(lowered));
        }
        else if (key[0] == '"')
        {
            out.append(StringId::decodeString(Unicode::narrowToWide(key.c_str() + 1)));
        }
        else
        {
            const StringId sid(ObjectAttributeManager::ms_nameStringTable, Unicode::toLower(key));
            out.append(sid.localize());
        }
    }
}

const std::string ObjectAttributeManager::ms_nameStringTable = "obj_attr_n";

void ObjectAttributeManager::install()
{
    s_installed = true;
    s_minimalAttributeNames.clear();
    s_minimalCategoryNames.clear();
    s_requestSet.clear();

    static const char *const names[] = {"condition", "contents", "counter_charges_remaining", "counter_uses_remaining", "craft_tool_status",
                                        "craft_tool_time", "data_volume", "resource_class", "resource_contents", "resource_name",
                                        "travel_arrival_planet", "travel_arrival_point", "travel_departure_planet", "travel_departure_point",
                                        "volume", "waypoint_planet", "weapon_cert_status", "manf_limit", "factory_count"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        s_minimalAttributeNames.push_back(names[i]);
}

void ObjectAttributeManager::remove()
{
    s_installed = false;
}

bool ObjectAttributeManager::isInstalled()
{
    return s_installed;
}

void ObjectAttributeManager::reset()
{
    s_attribs.clear();
}

void ObjectAttributeManager::update(float)
{
    if (s_requestSet.empty())
        return;

    // "<id> <id> ... " : every id followed by one space
    std::string batch;
    for (std::set<NetworkId>::const_iterator i = s_requestSet.begin(); i != s_requestSet.end(); ++i)
    {
        batch += i->getValueString();
        batch += ' ';
    }
    static const uint32_t hash_getAttributesBatch = Crc::normalizeAndCalculate("getAttributesBatch");
    if (ClientObjectExternals::hooks().enqueueCommand)
        ClientObjectExternals::hooks().enqueueCommand(hash_getAttributesBatch, NetworkId::cms_invalid, Unicode::narrowToWide(batch));
    s_requestSet.clear();
}

bool ObjectAttributeManager::hasAttributesForId(const NetworkId &id)
{
    return s_attribs.find(id) != s_attribs.end();
}

void ObjectAttributeManager::requestUpdate(const NetworkId &id, bool updateIfAttributesAreEmpty)
{
    if (updateIfAttributesAreEmpty && hasAttributesForId(id))
        return;

    if (ClientObjectExternals::hooks().getSinglePlayer())
        updateAttributes(id, AttributeVector());
    else
        s_requestSet.insert(id);
}

void ObjectAttributeManager::updateAttributes(const NetworkId &id, const AttributeVector &av)
{
    if (id == NetworkId::cms_invalid)
        return;

    AttributeVector merged;
    Object *const object = NetworkIdManager::getObjectById(id);
    ClientObject *const clientObject = dynamic_cast<ClientObject *>(object);
    if (clientObject)
        populateMergedAttributes(*clientObject, merged, av);
    else
        merged = av;

    AttributeInfo &info = s_attribs[id];
    info.attribs = merged;
    info.frame = DatapadExternals::hooks().getFrameNumber();

    s_attributesChanged.emitMessage(id);
}

void ObjectAttributeManager::populateMergedAttributes(const ClientObject &obj, AttributeVector &mergedAttributeVector, const AttributeVector &av)
{
    if (&av != &mergedAttributeVector)
        mergedAttributeVector = av;

    const TangibleObject *const tangible = obj.asTangibleObject();                   // vtable +0x6c

    static AttributeVector tmpVector;
    tmpVector.clear();

    if (!tangible)
    {
        const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(&obj);
        if (waypoint)
        {
            //-- planet: StringId("planet_n", planet name without the instance mark), localized
            const StringId planetStringId("planet_n", waypoint->getPlanetName());
            tmpVector.push_back(AttributePair(SharedObjectAttributes::waypoint_planet, planetStringId.localize()));

            //-- region
            tmpVector.push_back(AttributePair(SharedObjectAttributes::waypoint_region, waypoint->getRegionName()));

            // position: "%d, %d, %d" of the three coordinates truncated toward zero
            {
                const Vector &location = waypoint->getLocation();
                char buf[256];
                std::snprintf(buf, sizeof(buf), "%d, %d, %d", static_cast<int>(location.x), static_cast<int>(location.y), static_cast<int>(location.z));
                buf[sizeof(buf) - 1] = '\0';
                tmpVector.push_back(AttributePair(SharedObjectAttributes::waypoint_position, Unicode::narrowToWide(buf)));
            }

            //-- active: ui:yes / ui:no
            {
                const Unicode::String active = waypoint->isWaypointActive() ? StringId(SharedStringIds::yes.table, SharedStringIds::yes.name).localize()
                                                                             : StringId(SharedStringIds::no.table, SharedStringIds::no.name).localize();
                tmpVector.push_back(AttributePair(SharedObjectAttributes::waypoint_active, active));
            }
        }

        tmpVector.insert(tmpVector.end(), mergedAttributeVector.begin(), mergedAttributeVector.end());
        if (&mergedAttributeVector != &tmpVector)
            mergedAttributeVector = tmpVector;
        return;
    }

    //-- print the original name (a player's name is its own)
    if (!tangible->isPlayerOrAttackerFlagged())
    {
        const StringId &sid = obj.getObjectNameStringId();
        if (sid.isValid())
        {
            Unicode::String originalName;
            if (sid.localize(originalName))
            {
                if (!(originalName == obj.getLocalizedName()))
                {
                    if (obj.asCreatureObject())                                       // vtable +0x5c
                        tmpVector.push_back(AttributePair(SharedObjectAttributes::original_name_creature, originalName));
                    else
                        tmpVector.push_back(AttributePair(SharedObjectAttributes::original_name, originalName));
                }
            }
        }
    }

    //-- the consider line of a creature that is no player: appended to the merged list (behind the server attributes)
    const CreatureObject *const creature = tangible->asCreatureObject();              // vtable +0x5c of the tangible
    if (creature && !creature->isPlayerOrAttackerFlagged())
    {
        Unicode::String message;
        DatapadExternals::hooks().getConMessage(*creature, message);                  // CuiCombatManager::getConText (the answer is not used)
        mergedAttributeVector.push_back(AttributePair(SharedObjectAttributes::consider, message));
    }

    //-- certifications: yes / no per certification the object requires, keyed "weapon_cert_status.@cmd_n:<cert>"
    {
        std::vector<std::string> certs;
        tangible->getRequiredCertifications(certs);
        for (std::vector<std::string>::const_iterator i = certs.begin(); i != certs.end(); ++i)
        {
            const CreatureObject *const player = DatapadExternals::hooks().getPlayerCreature();                // Game::getPlayerCreature
            if (!player)
                continue;
            // CreatureObject::hasCommand: the command list of the ghost (false without one)
            const Unicode::String active = player->hasCommand(*i) ? StringId(SharedStringIds::yes.table, SharedStringIds::yes.name).localize()
                                                                  : StringId(SharedStringIds::no.table, SharedStringIds::no.name).localize();
            tmpVector.push_back(AttributePair(SharedObjectAttributes::weapon_cert_status + ".@cmd_n:" + *i, active));
        }
    }

    if (!tmpVector.empty())
    {
        tmpVector.insert(tmpVector.end(), mergedAttributeVector.begin(), mergedAttributeVector.end());
        mergedAttributeVector = tmpVector;
    }
}

void ObjectAttributeManager::formatDebugInfo(const Object &object, Unicode::String &str)
{
    str.push_back(static_cast<Unicode::unicode_char_t>('\n'));

    const ClientObject *const clientObject = object.asClientObject();                 // vtable +0x40

    const Unicode::String yellowColorCode(ClientTextManager::getColorCode(PackedRgb::solidYellow));
    const Unicode::String resetColorCode(ClientTextManager::getResetTagCode());
    const std::string yellow = Unicode::wideToNarrow(yellowColorCode);
    const std::string reset = Unicode::wideToNarrow(resetColorCode);

    char tmp[256];
    if (!clientObject)
    {
        std::snprintf(tmp, sizeof(tmp), "%s%s%s: %s", yellow.c_str(), object.getDebugName(), reset.c_str(), object.getNetworkId().getValueString().c_str());
    }
    else
    {
        std::snprintf(tmp, sizeof(tmp), "%s%s%s (%s): %s", yellow.c_str(), Unicode::wideToNarrow(clientObject->getLocalizedName()).c_str(), reset.c_str(),
                  DatapadExternals::hooks().getGameObjectTypeCanonicalName(clientObject->getGameObjectType()).c_str(),
                  object.getNetworkId().getValueString().c_str());
    }
    tmp[sizeof(tmp) - 1] = '\0';
    str += Unicode::narrowToWide(tmp);
    str.append(1, static_cast<Unicode::unicode_char_t>('\n'));

    const char *const objectTemplateName = object.getObjectTemplateName();

    static const Unicode::String template_str_no_template = Unicode::narrowToWide("NO OBJECT TEMPLATE");
    static const Unicode::String template_str_prefix = yellowColorCode + Unicode::narrowToWide("Template: ") + resetColorCode;
    static const Unicode::String app_str_prefix = yellowColorCode + Unicode::narrowToWide("Appearance: ") + resetColorCode;
    static const Unicode::String app_str_no_app = Unicode::narrowToWide("NO APPEARANCE!");

    str += template_str_prefix + (objectTemplateName ? Unicode::narrowToWide(objectTemplateName) : template_str_no_template);
    str.append(1, static_cast<Unicode::unicode_char_t>('\n'));

    const Appearance *const app = object.getAppearance();                              // +0x28
    const AppearanceTemplate *const at = app ? app->getAppearanceTemplate() : 0;       // +4
    if (at)
        str += app_str_prefix + Unicode::narrowToWide(at->getName());
    else
        str += app_str_no_app;
    str.append(1, static_cast<Unicode::unicode_char_t>('\n'));

    const Vector pos = object.getPosition_w();
    std::snprintf(tmp, sizeof(tmp), "%sPosition:%s %5.2f,%5.2f,%5.2f\n", yellow.c_str(), reset.c_str(), static_cast<double>(pos.x), static_cast<double>(pos.y), static_cast<double>(pos.z));
    tmp[sizeof(tmp) - 1] = '\0';
    str += Unicode::narrowToWide(tmp);

    const TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : 0;      // vtable +0x6c
    const CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;      // vtable +0x5c
    const bool isVehicle = creature && GameObjectTypes::isTypeOf(static_cast<unsigned int>(creature->getGameObjectType()), 0x10000);

    if (creature && !isVehicle)
    {
        // "HP: current / current maximum (maximum less wounds) / maximum" of the health attribute
        std::snprintf(tmp, sizeof(tmp), "%sHP:%s %3d/%3d/%3d", yellow.c_str(), reset.c_str(), creature->getAttribute(0), creature->getMaxAttribute(0) - creature->getAttributeWound(0),
                  creature->getMaxAttribute(0));
        tmp[sizeof(tmp) - 1] = '\0';
        str += Unicode::narrowToWide(tmp);
    }
    else if (tangible)
    {
        std::snprintf(tmp, sizeof(tmp), "%sHP:%s %3d/%d", yellow.c_str(), reset.c_str(), tangible->getMaxHitPoints() - tangible->getDamageTaken(), tangible->getMaxHitPoints());
        tmp[sizeof(tmp) - 1] = '\0';
        str += Unicode::narrowToWide(tmp);
    }

    const ClientMissionObject *const mission = dynamic_cast<const ClientMissionObject *>(&object);
    if (mission)
        str += Unicode::narrowToWide(yellow + "Internal name:  " + reset + mission->getTitle().getCanonicalRepresentation() + "\n");
}

void ObjectAttributeManager::handleAttributeListMessage(const AttributeListMessage &message)
{
    AttributeVector av;
    const std::vector<AttributeEntry> &in = message.getAttributes();
    for (size_t i = 0; i < in.size(); ++i)
        av.push_back(AttributePair(in[i].first, Unicode::String(in[i].second.begin(), in[i].second.end())));
    updateAttributes(NetworkId(message.getObjectId()), av);
}

bool ObjectAttributeManager::getAttributes(const NetworkId &id, AttributeVector &av, bool forceUpdate, bool updateIfAttributesAreEmpty)
{
    int frame = 0;
    return getAttributesIfNewer(id, av, frame, forceUpdate, updateIfAttributesAreEmpty);
}

bool ObjectAttributeManager::getAttributesIfNewer(const NetworkId &id, AttributeVector &av, int &frame, bool forceUpdate, bool updateIfAttributesAreEmpty)
{
    if (forceUpdate)
        requestUpdate(id, false);

    const std::map<NetworkId, AttributeInfo>::const_iterator it = s_attribs.find(id);
    if (it == s_attribs.end())
    {
        if (updateIfAttributesAreEmpty)
            requestUpdate(id, false);
        return true;
    }

    const AttributeInfo &info = it->second;
    if (frame != 0 && info.frame <= frame)
        return false;

    frame = info.frame;
    av = info.attribs;
    return true;
}

void ObjectAttributeManager::setObjectAttributesDirty(const NetworkId &id)
{
    const std::map<NetworkId, AttributeInfo>::iterator it = s_attribs.find(id);
    if (it != s_attribs.end())
    {
        it->second.frame = 0;
        requestUpdate(id, false);
    }
}

ObjectAttributeManager::AttributePair *ObjectAttributeManager::findAttribute(AttributeVector &av, const std::string &name)
{
    for (AttributeVector::iterator i = av.begin(); i != av.end(); ++i)
        if (SWG_STRICMP(i->first.c_str(), name.c_str()) == 0)
            return &*i;
    return 0;
}

bool ObjectAttributeManager::formatAttributes(const NetworkId &id, Unicode::String &str, bool minimal)
{
    int frame = 0;
    return formatAttributesIfNewer(id, str, minimal, frame);
}

bool ObjectAttributeManager::formatAttributesIfNewer(const NetworkId &id, Unicode::String &str, bool minimal, int &frame)
{
    AttributeVector av;
    if (!getAttributesIfNewer(id, av, frame, false, false))
        return false;
    formatAttributes(av, str, minimal);
    return true;
}

void ObjectAttributeManager::formatAttributes(const AttributeVector &av, Unicode::String &str, bool minimal)
{
    std::string category;
    std::string key;
    std::string inCategory;

    for (AttributeVector::const_iterator it = av.begin(); it != av.end(); ++it)
    {
        const std::string &fullKey = it->first;
        if (fullKey.empty())
            continue;

        const std::string::size_type dotpos = fullKey.find('.');
        category.clear();
        key.clear();
        if (dotpos == std::string::npos)
        {
            key = fullKey;
        }
        else
        {
            category = fullKey.substr(0, dotpos);
            key = fullKey.substr(dotpos + 1);
        }

        if (key.empty())
            continue;

        //-- only print the minimal attributes
        if (minimal)
        {
            const bool categoryListed = !category.empty() && std::binary_search(s_minimalCategoryNames.begin(), s_minimalCategoryNames.end(), category);
            if (!categoryListed && !std::binary_search(s_minimalAttributeNames.begin(), s_minimalAttributeNames.end(), key))
                continue;
        }

        if (category != inCategory)
        {
            if (!category.empty())
            {
                str.append(categoryColor);
                appendDisplayKey(category, str);
                str.append(unindent);
            }
            inCategory = category;
        }

        str.append(keyColor);
        if (!inCategory.empty())
            str.append(category_preindent);
        appendDisplayKey(key, str);

        if (it->second.empty())
        {
            str.push_back(static_cast<Unicode::unicode_char_t>('\n'));
        }
        else
        {
            str.append(inCategory.empty() ? indent : category_indent);
            str.append(StringId::decodeString(it->second));
            str.append(unindent);
        }
    }
}

ObjectAttributeManager::AttributesChangedTransceiver &ObjectAttributeManager::getAttributesChangedTransceiver()
{
    return s_attributesChanged;
}

size_t ObjectAttributeManager::getCachedCount() { return s_attribs.size(); }
size_t ObjectAttributeManager::getPendingRequestCount() { return s_requestSet.size(); }
const std::vector<std::string> &ObjectAttributeManager::getMinimalAttributeNames() { return s_minimalAttributeNames; }

int ObjectAttributeManager::getCachedFrame(const NetworkId &id)
{
    const std::map<NetworkId, AttributeInfo>::const_iterator it = s_attribs.find(id);
    return it == s_attribs.end() ? -1 : it->second.frame;
}
