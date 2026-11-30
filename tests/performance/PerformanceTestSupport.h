// PerformanceTestSupport.h -- TEST-ONLY helpers of the performance tests: an in-memory IFF provider with the performance / particle data tables, the creature environment of the
// creature tests, a recording clientAudio, and real particle effect appearances (an effect without emitter groups, built through the loader of the data package).
#ifndef SWG_TESTS_PERFORMANCE_PERFORMANCETESTSUPPORT_H
#define SWG_TESTS_PERFORMANCE_PERFORMANCETESTSUPPORT_H

#include "TestHarness.h"

#include "Appearance.h"
#include "CachedNetworkId.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CrcString.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEffectDescription.h"
#include "ParticleIff.h"
#include "PerThreadData.h"
#include "PerformanceExternals.h"
#include "PlayerMusicManager.h"
#include "PlayerMusicManagerParticleSystem.h"
#include "SlotIdManager.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

// CreatureObject befriends this name for tests
struct CreatureObjectTestAccess
{
    static void setPerformanceType(CreatureObject &c, int type) { c.m_performanceType.set(type); }                       // fires CreatureObject::performanceTypeChanged
    static void setListenTarget(CreatureObject &c, const NetworkId &id) { c.m_performanceListenTarget.set(id); }
    static void setGroup(CreatureObject &c, const NetworkId &id) { c.m_group.set(CachedNetworkId(id)); }                  // fires groupChanged (the group registry)
    static void setSkillMod(CreatureObject &c, const char *name, int base, int bonus) { c.m_skillMods.set(name, std::make_pair(base, bonus)); }
};

namespace PerfTest
{
    // ---- an in-memory IFF provider and DTII tables -----------------------------------------------------------------------------------------------
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }

    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    inline MemoryProvider &provider() { static MemoryProvider p; return p; }

    // DTII / 0001: columns with the types "s" (string) and "i" (int)
    inline std::string table(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP;
        le32(colsP, static_cast<uint32_t>(cols.size()));
        for (size_t i = 0; i < cols.size(); ++i) { colsP += cols[i]; colsP += '\0'; }
        std::string typeP;
        for (size_t i = 0; i < types.size(); ++i) { typeP += types[i]; typeP += '\0'; }
        std::string rowsP;
        le32(rowsP, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                if (types[c][0] == 's')
                {
                    rowsP += rows[r][c];
                    rowsP += '\0';
                }
                else
                    le32(rowsP, static_cast<uint32_t>(std::atoi(rows[r][c].c_str())));
            }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    // the tables of PlayerMusicManager::install: two songs (the instrument of the second is 0) and one row of another performance type between them
    inline void addTables()
    {
        MemoryProvider &p = provider();
        std::vector<std::string> cols, types;
        const char *names[] = {"type", "intro", "mainloop", "flourish1", "flourish2", "flourish3", "flourish4", "flourish5", "flourish6", "flourish7", "flourish8", "outro", "instrumentAudioId"};
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        {
            cols.push_back(names[i]);
            types.push_back(i == 0 || i == 12 ? "i" : "s");
        }
        std::vector<std::vector<std::string> > rows;
        for (int song = 1; song <= 3; ++song)
        {
            std::vector<std::string> row;
            const std::string s = std::to_string(song);
            row.push_back(std::to_string(static_cast<int>(song == 2 ? 12345 : CrcString::rawCrc("music"))));      // the middle row is not a music performance
            row.push_back("snd/s" + s + "_intro");
            row.push_back("snd/s" + s + "_loop");
            for (int f = 1; f <= 8; ++f)
                row.push_back("snd/s" + s + "_f" + std::to_string(f));
            row.push_back("snd/s" + s + "_outro");
            row.push_back(song == 1 ? "7" : "0");
            rows.push_back(row);
        }
        p.files["datatables/performance/performance.iff"] = table(cols, types, rows);

        std::vector<std::string> pc(2), pt(2);
        pc[0] = "name"; pc[1] = "path"; pt[0] = "s"; pt[1] = "s";
        std::vector<std::vector<std::string> > prow;
        const char *particles[][2] = {{"musicLoopBoring", "fx/boring.prt"}, {"musicLoopEntertaining", "fx/entertaining.prt"}, {"musicPaused", "fx/paused.prt"},
                                      {"musicNotListening", "fx/notlistening.prt"}};
        for (int i = 0; i < 4; ++i)
        {
            std::vector<std::string> row;
            row.push_back(particles[i][0]);
            row.push_back(particles[i][1]);
            prow.push_back(row);
        }
        p.files["datatables/player_music/music_particles.iff"] = table(pc, pt, prow);

        std::vector<std::string> fc(2), ft(2);
        fc[0] = "index"; fc[1] = "path"; ft[0] = "i"; ft[1] = "s";
        const char *levels[] = {"low", "medium", "high"};
        for (int level = 0; level < 3; ++level)
        {
            std::vector<std::vector<std::string> > frows;
            std::vector<std::string> a, b;
            a.push_back("1"); a.push_back(std::string("fx/") + levels[level] + "1.prt");
            b.push_back("3"); b.push_back(std::string("fx/") + levels[level] + "3.prt");
            frows.push_back(a);
            frows.push_back(b);
            p.files[std::string("datatables/player_music/flourish_") + levels[level] + "_particles.iff"] = table(fc, ft, frows);
        }
    }

    // ---- the creature environment (the set up of the creature controller tests) ------------------------------------------------------------------
    inline void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    inline void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        provider().files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        addTables();
        IffSource::setProvider(&provider());
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
    }

    inline Archive::ByteStream makeCreo4()
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, 5.376f);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.549f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    struct Creature
    {
        ClientCreatureObjectTemplate *tmpl;
        CreatureObject *creature;
        Creature() : tmpl(0), creature(0) {}
        CreatureObject *operator->() const { return creature; }
        NetworkId id() const { return creature->getNetworkId(); }
    };

    inline Creature makeCreature(int64_t id)
    {
        Creature c;
        c.tmpl = new ClientCreatureObjectTemplate("object/creature/test/shared_w12_06.iff");
        c.creature = dynamic_cast<CreatureObject *>(c.tmpl->createObject());
        c.creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4();
        Archive::ReadIterator ri = np.begin();
        c.creature->beginBaselines();
        c.creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        c.creature->endBaselines();
        c.creature->setController(new CreatureController(c.creature));
        NetworkIdManager::addObject(*c.creature);
        return c;
    }
    inline void destroy(Creature &c)
    {
        NetworkIdManager::removeObject(*c.creature);
        delete c.creature;
        delete c.tmpl;
        c = Creature();
    }

    // ---- recording clientAudio ---------------------------------------------------------------------------------------------------------------------
    struct AudioRecorder
    {
        std::vector<std::string> log;
        int nextId;
        std::set<int> valid;
        bool enabled;
        std::map<int, void (*)()> endCallbacks;
        std::map<int, float> volume;
        std::map<int, bool> autoDelete;
        std::map<int, int> soundTime;
        AudioRecorder() : nextId(1), enabled(true) {}
        void clear() { log.clear(); nextId = 1; valid.clear(); endCallbacks.clear(); volume.clear(); autoDelete.clear(); soundTime.clear(); enabled = true; }
        int count(const std::string &prefix) const
        {
            int n = 0;
            for (size_t i = 0; i < log.size(); ++i)
                if (log[i].compare(0, prefix.size(), prefix) == 0)
                    ++n;
            return n;
        }
        std::vector<std::string> attaches() const
        {
            std::vector<std::string> v;
            for (size_t i = 0; i < log.size(); ++i)
                if (log[i].compare(0, 7, "attach ") == 0)
                    v.push_back(log[i]);
            return v;
        }
    };
    inline AudioRecorder &rec() { static AudioRecorder r; return r; }

    inline SoundId rAttach(const char *path, Object *object)
    {
        AudioRecorder &r = rec();
        const int id = r.nextId++;
        r.valid.insert(id);
        r.log.push_back(std::string("attach ") + path + " " + std::to_string(object->getNetworkId().getValue()));
        return SoundId(id, path);
    }
    inline void rStop(const SoundId &s, float) { rec().log.push_back("stop " + std::to_string(s.getId())); rec().valid.erase(s.getId()); }
    inline bool rValid(const SoundId &s) { return rec().valid.count(s.getId()) != 0; }
    inline void rAutoDelete(const SoundId &s, bool b) { rec().autoDelete[s.getId()] = b; }
    inline void rVolume(const SoundId &s, float v) { rec().volume[s.getId()] = v; rec().log.push_back("volume " + std::to_string(s.getId()) + " " + std::to_string(static_cast<double>(v))); }
    inline void rSetTime(const SoundId &s, int t) { rec().soundTime[s.getId()] = t; }
    inline bool rGetTime(const SoundId &s, int &t) { std::map<int, int>::const_iterator i = rec().soundTime.find(s.getId()); t = i == rec().soundTime.end() ? 0 : i->second; return true; }
    inline void rEndCallback(const SoundId &s, void (*cb)()) { rec().endCallbacks[s.getId()] = cb; }
    inline bool rEnabled() { return rec().enabled; }
    inline void rAlter() { rec().log.push_back("alter"); }

    inline std::vector<std::string> &actions()
    {
        static std::vector<std::string> a;
        return a;
    }
    inline void rPlayAction(CreatureObject &c, const char *name) { actions().push_back(std::to_string(c.getNetworkId().getValue()) + " " + name); }

    // real particle effect appearances: an effect without emitter groups, named like the requested path (the template name is what ParticleSystem compares)
    inline std::vector<std::string> &createdEffects()
    {
        static std::vector<std::string> v;
        return v;
    }
    inline Appearance *rCreateEffect(const char *path)
    {
        createdEffects().push_back(path);
        ParticleEffectDescription effect;
        effect.initializeDefault();
        ParticleEffectDescription::ParticleEmitterGroupDescriptions groups;
        effect.setParticleEmitterGroupDescriptions(groups);
        ParticleTiming timing;
        timing.setLoopCount(-1, -1);
        effect.setParticleTiming(timing);
        ParticleIff::Writer writer;
        effect.write(writer);
        Iff iff(writer.bytes());
        const ParticleEffectAppearanceTemplate *const tmpl = new ParticleEffectAppearanceTemplate(path, &iff);   // lives for the whole process like an AppearanceTemplateList entry
        return tmpl->createAppearance();
    }
    inline CreatureObject *&playerCreature()
    {
        static CreatureObject *p = 0;
        return p;
    }
    inline CreatureObject *rPlayer() { return playerCreature(); }
    inline void rNotifications(Object &) {}

    inline void installRecorders()
    {
        PerformanceExternals::AudioHooks &a = PerformanceExternals::audio();
        a.attachSound = &rAttach;
        a.stopSound = &rStop;
        a.isSoundValid = &rValid;
        a.setAutoDelete = &rAutoDelete;
        a.setSoundVolume = &rVolume;
        a.setCurrentSoundTime = &rSetTime;
        a.getCurrentSoundTime = &rGetTime;
        a.setEndOfSampleCallBack = &rEndCallback;
        a.isEnabled = &rEnabled;
        a.alterListener = &rAlter;
        PerformanceExternals::Hooks &h = PerformanceExternals::hooks();
        h.getPlayerCreature = &rPlayer;
        h.createParticleAppearance = &rCreateEffect;
        h.addObjectNotifications = &rNotifications;
        h.playSkillAction = &rPlayAction;
    }
}

#endif
