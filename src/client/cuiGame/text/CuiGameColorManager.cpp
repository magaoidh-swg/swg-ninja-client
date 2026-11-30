#include "CuiGameColorManager.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    // the three parallel arrays of (names, ranges, colours) and their guard byte
    struct Entry
    {
        const char *name;   // the strings
        float range;
        UIColor color;
    };

    bool s_installed = false;
    std::string s_names[CuiGameColorManager::T_numTypes];
    float s_ranges[CuiGameColorManager::T_numTypes];
    UIColor s_colors[CuiGameColorManager::T_numTypes];

    CuiGameColorManager::NameBlinkManager s_nameBlinkManager;   // constructed by the static initialiser

    void checkType(CuiGameColorManager::Type type)
    {
        if (static_cast<unsigned>(type) >= static_cast<unsigned>(CuiGameColorManager::T_numTypes))
        {
            // the original indexes the arrays unchecked
            std::fprintf(stderr, "CuiGameColorManager: type %d out of range\n", static_cast<int>(type));
            std::abort();
        }
    }
}

const float CuiGameColorManager::NameBlinkManager::secondsToBlink = 5.0f;

// the store order of the original is the order of its assignments; the VALUES are what matters (each address was matched to its index).
void CuiGameColorManager::install()
{
    if (s_installed)
        return;
    s_installed = true;

    const Entry table[T_numTypes] = {
        { "default", 1.0f, UIColor::white },                     // colour: the global at (UIColor::white)
        { "player", 1.5f, UIColor(0x00, 0xcc, 0xdd) },           // 0xFFDDCC00
        { "group", 1000.0f, UIColor(0x00, 0xff, 0x00) },         // 0xFF00FF00
        { "groupLeader", 1000.0f, UIColor(0xff, 0x44, 0xcc) },   // 0xFFCC44FF
        { "npc", 1.0f, UIColor(0xff, 0xff, 0xff) },              // 0xFFFFFFFF
        { "attackable", 1.0f, UIColor(0xff, 0xdd, 0x00) },       // 0xFF00DDFF
        { "canAttackYou", 1.5f, UIColor(0xff, 0x00, 0x00) },     // 0xFF0000FF
        { "willBeDeclared", 1.5f, UIColor(0xaa, 0xff, 0xaa) },   // 0xFFAAFFAA
        { "wasDeclared", 1.5f, UIColor(0x44, 0xff, 0x44) },      // 0xFF44FF44
        { "faction", 1.0f, UIColor(0xaa, 0x00, 0xff) },          // 0xFFFF00AA
        { "factionNpc", 1.0f, UIColor(0xee, 0xaa, 0xff) },       // 0xFFFFAAEE
        { "target", 1000.0f, UIColor(0x00, 0x44, 0xff) },        // 0xFFFF4400
        { "combatTarget", 1000.0f, UIColor(0xff, 0xaa, 0x00) },  // 0xFF00AAFF
        { "corpse", 1.0f, UIColor(0xbb, 0xbb, 0xbb) },           // 0xFFBBBBBB
        { "yourCorpse", 1000.0f, UIColor(0xbb, 0xbb, 0xbb) },    // 0xFFBBBBBB
        { "turretTarget", 1000.0f, UIColor(0xbb, 0xbb, 0xbb) },
        { "miningAsteroidStatic", 4000.0f, UIColor(0x44, 0xff, 0x44) },
        { "miningAsteroidDynamic", 4000.0f, UIColor(0xaa, 0xff, 0xaa) },
    };
    for (int i = 0; i < T_numTypes; ++i)
    {
        s_names[i] = table[i].name;
        s_ranges[i] = table[i].range;
        s_colors[i] = table[i].color;
    }
}

bool CuiGameColorManager::isInstalled() { return s_installed; }

const UIColor &CuiGameColorManager::getColorForType(Type type)
{
    install();
    checkType(type);
    return s_colors[type];
}

float CuiGameColorManager::getRangeModForType(Type type)
{
    install();
    checkType(type);
    return s_ranges[type];
}

const std::string &CuiGameColorManager::getNameForType(Type type)
{
    install();
    checkType(type);
    return s_names[type];
}

CuiGameColorManager::NameBlinkManager &CuiGameColorManager::getNameBlinkManager() { return s_nameBlinkManager; }

void CuiGameColorManager::update(float deltaTimeSeconds) { s_nameBlinkManager.update(deltaTimeSeconds); }

CuiGameColorManager::NameBlinkManager::NameBlinkManager() : m_registeredObjects() {}

// the entry is created with 5.0 seconds only when the id is not registered yet
void CuiGameColorManager::NameBlinkManager::registerObjectToBlink(const NetworkId &id)
{
    if (m_registeredObjects.find(id) == m_registeredObjects.end())
        m_registeredObjects[id] = secondsToBlink;
}

// the value (x87 extended in the original) is t - (int)t - 0.5, then reduced by 0.5 while above 0.5; the name blinks while the result is positive
bool CuiGameColorManager::NameBlinkManager::shouldObjectNameBlink(const NetworkId &id) const
{
    const ObjectToTime::const_iterator it = m_registeredObjects.find(id);
    if (it == m_registeredObjects.end())
        return false;
    const double t = static_cast<double>(it->second);
    double value = (t - static_cast<double>(static_cast<int>(t))) - 0.5;   // __ftol truncation
    while (0.5 < value)
        value -= 0.5;
    return 0.0 < value;
}

// every time shrinks by the step (in float); the entries that fell below zero are erased
void CuiGameColorManager::NameBlinkManager::update(float deltaTimeSeconds)
{
    for (ObjectToTime::iterator it = m_registeredObjects.begin(); it != m_registeredObjects.end();)
    {
        it->second = it->second - deltaTimeSeconds;
        if (it->second < 0.0f)
            it = m_registeredObjects.erase(it);
        else
            ++it;
    }
}

float CuiGameColorManager::NameBlinkManager::getSecondsLeft(const NetworkId &id) const
{
    const ObjectToTime::const_iterator it = m_registeredObjects.find(id);
    return it == m_registeredObjects.end() ? -1.0f : it->second;
}
