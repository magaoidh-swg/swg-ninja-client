// LightsaberCollisionManager.cpp -- see LightsaberCollisionManager.h.
#include "LightsaberCollisionManager.h"

#include "LightsaberExternals.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "LightsaberAppearance.h"
#include "Object.h"
#include "Random.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>

using LightsaberCollisionManagerNamespace::BladeInfo;

namespace
{
    bool s_installed = false;
    std::vector<BladeInfo *> s_blades;
    ClashCooldownMap *s_cooldowns = nullptr;

    const float kRandomScale = 4.656613e-10f;
    const uint32_t kPrimes[28] = { 53u, 97u, 193u, 389u, 769u, 1543u, 3079u, 6151u, 12289u, 24593u, 49157u, 98317u, 196613u, 393241u, 786433u, 1572869u, 3145739u,
                                   6291469u, 12582917u, 25165843u, 50331653u, 100663319u, 201326611u, 402653189u, 805306457u, 1610612741u, 3221225473u, 4294967291u };

    // first prime >= n; the last one when n is larger than all (lower_bound over the prime table, then the 0xfffffffb fallback)
    uint32_t nextPrime(uint32_t n)
    {
        const uint32_t *p = std::lower_bound(kPrimes, kPrimes + 28, n);
        return p == kPrimes + 28 ? 0xfffffffbu : *p;
    }

    uint32_t lowWord(const NetworkId &id) { return static_cast<uint32_t>(static_cast<uint64_t>(id.getValue())); }

    // the three clash events; pickClashEvent picks one
    const CrcLowerString &eventClashLight() { static const ConstCharCrcLowerString s("clash_light"); return s; }
    const CrcLowerString &eventClashMedium() { static const ConstCharCrcLowerString s("clash_medium"); return s; }
    const CrcLowerString &eventClashHeavy() { static const ConstCharCrcLowerString s("clash_heavy"); return s; }

    // a random value, (float)Random::random() * 2^-31: below 0.7 is light, below 0.97 medium, else heavy (NaN heavy)
    const CrcLowerString &pickClashEvent()
    {
        const X87::Rounder rd;
        const double value = rd(static_cast<double>(Random::random()) * static_cast<double>(kRandomScale));
        if (value < static_cast<double>(0.7f))
            return eventClashLight();
        if (value < static_cast<double>(0.97f))
            return eventClashMedium();
        return eventClashHeavy();
    }

    // a fresh cooldown, (0.5 - 0.2) * random * 2^-31 + 0.2 seconds
    float randomCooldown()
    {
        const X87::Rounder rd;
        const double random = static_cast<double>(Random::random());
        const double difference = rd(static_cast<double>(0.5f) - static_cast<double>(0.2f));
        return static_cast<float>(rd(rd(rd(difference * random) * static_cast<double>(kRandomScale)) + static_cast<double>(0.2f)));
    }

    // the part of update that is done for each of the two blades of a clash
    void handleClash(const BladeInfo &blade)
    {
        LightsaberAppearance *const appearance = blade.getAppearance();
        Object *const wielder = appearance->getWielder();
        if (!wielder)
            return;
        ClashCooldownMap::Node *const entry = s_cooldowns->find(wielder->getNetworkId());
        if (!entry || entry->timer <= 0.0f)
        {
            Object *const weapon = appearance->getOwner();                        // *(appearance + 0xc)
            if (!weapon)
                return;
            const CrcLowerString hardpoint(LightsaberAppearance::getMiddleHardpoint(blade.getBladeIndex()).getString());
            LightsaberExternals::hooks().playEvent(pickClashEvent(), wielder, weapon, hardpoint);
            if (!entry)
                s_cooldowns->insert(wielder->getNetworkId(), randomCooldown());
            else
                entry->timer = randomCooldown();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// ClashCooldownMap

ClashCooldownMap::ClashCooldownMap() : m_buckets(nextPrime(100), nullptr), m_count(0) {}

ClashCooldownMap::~ClashCooldownMap()
{
    for (size_t i = 0; i < m_buckets.size(); ++i)
        for (Node *node = m_buckets[i]; node;)
        {
            Node *const following = node->next;
            delete node;
            node = following;
        }
}

ClashCooldownMap::Node *ClashCooldownMap::find(const NetworkId &id) const
{
    for (Node *node = m_buckets[lowWord(id) % m_buckets.size()]; node; node = node->next)
        if (node->key == id)
            return node;
    return nullptr;
}

// grow to the next prime >= hint when there are fewer buckets than hint; the chains are re-linked head first
void ClashCooldownMap::resize(size_t hint)
{
    if (m_buckets.size() >= hint)
        return;
    const uint32_t wanted = nextPrime(static_cast<uint32_t>(hint));
    if (m_buckets.size() >= wanted)
        return;
    std::vector<Node *> grown(wanted, nullptr);
    for (size_t b = 0; b < m_buckets.size(); ++b)
        while (Node *const head = m_buckets[b])
        {
            m_buckets[b] = head->next;
            const size_t target = lowWord(head->key) % wanted;
            head->next = grown[target];
            grown[target] = head;
        }
    m_buckets.swap(grown);
}

ClashCooldownMap::Node *ClashCooldownMap::insert(const NetworkId &id, float timer)
{
    resize(m_count + 1);
    const size_t bucket = lowWord(id) % m_buckets.size();
    Node *const head = m_buckets[bucket];
    for (Node *node = head; node; node = node->next)
        if (node->key == id)
            return node;
    Node *const node = new Node();
    node->key = id;
    node->timer = timer;
    node->next = head;
    m_buckets[bucket] = node;
    ++m_count;
    return node;
}

ClashCooldownMap::Node *ClashCooldownMap::first() const
{
    for (size_t b = 0; b < m_buckets.size(); ++b)
        if (m_buckets[b])
            return m_buckets[b];
    return nullptr;
}

ClashCooldownMap::Node *ClashCooldownMap::next(const Node *node) const
{
    if (node->next)
        return node->next;
    for (size_t b = lowWord(node->key) % m_buckets.size() + 1; b < m_buckets.size(); ++b)
        if (m_buckets[b])
            return m_buckets[b];
    return nullptr;
}

// the tail of update: unlink from the chain, free, --count
void ClashCooldownMap::erase(Node *node)
{
    Node **link = &m_buckets[lowWord(node->key) % m_buckets.size()];
    while (*link && *link != node)
        link = &(*link)->next;
    if (!*link)
        return;
    *link = node->next;
    delete node;
    --m_count;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// BladeInfo

LightsaberCollisionManagerNamespace::BladeInfo::BladeInfo(LightsaberAppearance *appearance, int bladeIndex)
: m_object(appearance->getOwner()), m_appearance(appearance), m_bladeIndex(bladeIndex), m_currentIsSecond(true)
{
    for (int s = 0; s < 2; ++s)
        for (int k = 0; k < 6; ++k)
            m_segment[s][k] = 0.0f;
    appearance->getBladeEndpoints(bladeIndex, m_segment[0]);
    for (int k = 0; k < 6; ++k)
        m_segment[1][k] = m_segment[0][k];
}

LightsaberCollisionManagerNamespace::BladeInfo::~BladeInfo() {}

// the current segment becomes the other one, which is refreshed from the hardpoints
void LightsaberCollisionManagerNamespace::BladeInfo::swap()
{
    m_currentIsSecond = !m_currentIsSecond;
    m_appearance->getBladeEndpoints(m_bladeIndex, m_currentIsSecond ? m_segment[1] : m_segment[0]);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the manager

// the hash_map itself is a static object built at start up in the original; here install creates it, so update needs install
void LightsaberCollisionManager::install()
{
    s_cooldowns = new ClashCooldownMap();
    s_installed = true;
    ExitChain::add(&LightsaberCollisionManager::remove, "LightsaberCollisionManager", 0, false);
}

void LightsaberCollisionManager::remove()
{
    s_installed = false;
    for (size_t i = 0; i < s_blades.size(); ++i)
        delete s_blades[i];
    s_blades.clear();
    std::vector<BladeInfo *>().swap(s_blades);
    delete s_cooldowns;
    s_cooldowns = nullptr;
}

bool LightsaberCollisionManager::isInstalled() { return s_installed; }

namespace
{
    // the live record of (appearance, index), else the end of the vector
    size_t findBlade(const LightsaberAppearance *appearance, int bladeIndex)
    {
        for (size_t i = 0; i < s_blades.size(); ++i)
            if (s_blades[i]->getObject() && s_blades[i]->getAppearance() == appearance && s_blades[i]->getBladeIndex() == bladeIndex)
                return i;
        return s_blades.size();
    }
}

void LightsaberCollisionManager::addBlade(LightsaberAppearance *appearance, int bladeIndex)
{
    const size_t found = findBlade(appearance, bladeIndex);
    if (found == s_blades.size() || !s_blades[found])
        s_blades.push_back(new BladeInfo(appearance, bladeIndex));
}

void LightsaberCollisionManager::removeBlade(LightsaberAppearance *appearance, int bladeIndex)
{
    const size_t found = findBlade(appearance, bladeIndex);
    if (found == s_blades.size() || !s_blades[found])
        return;
    delete s_blades[found];
    s_blades.erase(s_blades.begin() + static_cast<std::ptrdiff_t>(found));
}

// the smallest and the largest of four values, with the comparison structure of the original: a value above the maximum becomes the maximum, otherwise
// a value below the minimum becomes the minimum (a NaN does neither)
void LightsaberCollisionManager::range(float a, float b, float c, float d, float &minimum, float &maximum)
{
    maximum = -FLT_MAX;   // -3.4028235e+38
    minimum = FLT_MAX;
    if (maximum < a)
        maximum = a;
    if (a < minimum)
        minimum = a;
    if (b > maximum)
        maximum = b;
    else if (b < minimum)
        minimum = b;
    if (c > maximum)
        maximum = c;
    else if (c < minimum)
        minimum = c;
    if (maximum < d)
    {
        maximum = d;
        return;
    }
    if (d < minimum)
        minimum = d;
}

bool LightsaberCollisionManager::rangesOverlap(float a1, float b1, float c1, float d1, float a2, float b2, float c2, float d2)
{
    float minimum1, maximum1, minimum2, maximum2;
    range(a1, b1, c1, d1, minimum1, maximum1);
    range(a2, b2, c2, d2, minimum2, maximum2);
    // the compare of the first pair fails only when max1 < min2, the second only when min1 > max2; an unordered (NaN) comparison passes
    if (maximum1 < minimum2)
        return false;
    if (minimum1 > maximum2)
        return false;
    return true;
}

// the segments are (base xyz, tip xyz); A is the previous and current segment of one blade, B of the other
bool LightsaberCollisionManager::sweptBoxesOverlap(const float *previousA, const float *currentA, const float *previousB, const float *currentB)
{
    for (int axis = 0; axis < 3; ++axis)
        if (!rangesOverlap(previousA[axis], previousA[axis + 3], currentA[axis], currentA[axis + 3], previousB[axis], previousB[axis + 3], currentB[axis], currentB[axis + 3]))
            return false;
    return true;
}

void LightsaberCollisionManager::update(float elapsedTime)
{
    // 1. drop the records whose saber is gone (the last one is only dropped from the count: the vector keeps it), refresh the segment of the others
    int count = static_cast<int>(s_blades.size());
    int index = 0;
    int last = count - 1;
    while (index < count)
    {
        BladeInfo *const blade = s_blades[static_cast<size_t>(index)];
        if (!blade->getObject())
        {
            if (index < last)
            {
                s_blades[static_cast<size_t>(index)] = s_blades[static_cast<size_t>(count - 1)];
                s_blades.pop_back();
                delete blade;   // deviation: the original only overwrites the slot and leaks the record (no observable effect besides memory)
            }
            --count;
            --last;
        }
        else
        {
            blade->swap();
            ++index;
        }
    }

    // 2. every pair of live blades of different sabers whose swept boxes overlap
    for (int a = 0; a + 1 < count; ++a)
    {
        BladeInfo *const bladeA = s_blades[static_cast<size_t>(a)];
        if (!bladeA->getObject())
            continue;
        for (int b = a + 1; b < count; ++b)
        {
            BladeInfo *const bladeB = s_blades[static_cast<size_t>(b)];
            if (!bladeB->getObject())
                continue;
            if (bladeB->getAppearance() == bladeA->getAppearance())
                continue;
            if (!sweptBoxesOverlap(bladeA->getPreviousSegment(), bladeA->getCurrentSegment(), bladeB->getPreviousSegment(), bladeB->getCurrentSegment()))
                continue;
            handleClash(*bladeA);
            handleClash(*bladeB);
        }
    }

    // 3. the cooldowns run down
    for (ClashCooldownMap::Node *node = s_cooldowns->first(); node; node = s_cooldowns->next(node))
        node->timer = node->timer - elapsedTime;

    // 4. the first cooldown (in container order) that has run 60 seconds past zero is erased; one entry per update
    for (ClashCooldownMap::Node *node = s_cooldowns->first(); node; node = s_cooldowns->next(node))
        if (!(node->timer > -60.0f) && !(node->timer != node->timer))   // `(timer < -60) == (timer == -60)` keeps walking (also over a NaN) while timer > -60
        {
            s_cooldowns->erase(node);
            break;
        }
}

int LightsaberCollisionManager::getBladeCount() { return static_cast<int>(s_blades.size()); }
const BladeInfo *LightsaberCollisionManager::getBlade(int index) { return s_blades[static_cast<size_t>(index)]; }
ClashCooldownMap &LightsaberCollisionManager::getCooldowns() { return *s_cooldowns; }
