// LightsaberCollisionManager.h -- detects lightsaber blades that cross each other and plays the clash effect.
//
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERCOLLISIONMANAGER_H
#define SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERCOLLISIONMANAGER_H

#include "NetworkId.h"
#include "Object.h"
#include "Watcher.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class LightsaberAppearance;


namespace LightsaberCollisionManagerNamespace
{
    class BladeInfo
    {
    public:
        BladeInfo(LightsaberAppearance *appearance, int bladeIndex);
        ~BladeInfo();

        const Object *getObject() const { return m_object.getPointer(); }
        LightsaberAppearance *getAppearance() const { return m_appearance; }
        int getBladeIndex() const { return m_bladeIndex; }
        void swap();
        const float *getCurrentSegment() const { return m_currentIsSecond ? m_segment[1] : m_segment[0]; }
        const float *getPreviousSegment() const { return m_currentIsSecond ? m_segment[0] : m_segment[1]; }

    private:
        BladeInfo(const BladeInfo &);
        BladeInfo &operator=(const BladeInfo &);

        ConstWatcher<Object> m_object;       // +0 / +4
        LightsaberAppearance *m_appearance;  // +8
        int m_bladeIndex;                    // +0xc
        float m_segment[2][6];               // +0x10, +0x28
        bool m_currentIsSecond;              // +0x40
    };
}

// The wielder clash cooldowns: the STLport hash_map<NetworkId, float> at (bucket vector.., element count).  The order in
// which update decays the timers and the entry it erases depend on the bucket order, so the container is reproduced: 28 primes, initial bucket count
// = the first prime >= 100, a node is inserted at the head of the chain of bucket (low 32 bits of the id) % buckets, and the table grows to the next prime >= count + 1
// before an insertion when it has fewer buckets than that, re-linking the old chains from the first to the last node.
class ClashCooldownMap
{
public:
    struct Node
    {
        Node *next;          // +0
        NetworkId key;       // +8
        float timer;         // +0x10
    };

    ClashCooldownMap();
    ~ClashCooldownMap();

    Node *find(const NetworkId &id) const;
    Node *insert(const NetworkId &id, float timer);       // resize + insert unique
    void  erase(Node *node);
    Node *first() const;
    Node *next(const Node *node) const;
    size_t size() const { return m_count; }
    size_t bucketCount() const { return m_buckets.size(); }

private:
    ClashCooldownMap(const ClashCooldownMap &);
    ClashCooldownMap &operator=(const ClashCooldownMap &);

    void resize(size_t hint);

    std::vector<Node *> m_buckets;   // begin, end
    size_t m_count;
};

class LightsaberCollisionManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void addBlade(LightsaberAppearance *appearance, int bladeIndex);
    static void removeBlade(LightsaberAppearance *appearance, int bladeIndex);
    static void update(float elapsedTime);

    // pure pieces
    static void  range(float a, float b, float c, float d, float &minimum, float &maximum);
    static bool  rangesOverlap(float a1, float b1, float c1, float d1, float a2, float b2, float c2, float d2);
    static bool  sweptBoxesOverlap(const float *previousA, const float *currentA, const float *previousB, const float *currentB);

    // test access
    static int   getBladeCount();                                // the registered BladeInfo records (live or dead)
    static const LightsaberCollisionManagerNamespace::BladeInfo *getBlade(int index);
    static ClashCooldownMap &getCooldowns();
};

#endif
