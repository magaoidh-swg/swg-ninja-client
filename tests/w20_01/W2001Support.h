// W2001Support.h -- TEST-ONLY helpers of the combat action tests (combat actions, projectiles, trails, playback scripts): synthetic playback scripts (.pst bytes built in
// memory and loaded through the real PlaybackScriptTemplate), a synthetic skeleton / skeletal appearance template for the actions that need a SkeletalAppearance2
// (hardpoints "hold_r", "lankle", "rankle", "hold_l"), and small appearances with an extent / hardpoints for plain objects.
#ifndef SWG_TESTS_W20_01_W2001SUPPORT_H
#define SWG_TESTS_W20_01_W2001SUPPORT_H

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "BoxExtent.h"
#include "CrcStrings.h"
#include "Extent.h"
#include "Iff.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "Quaternion.h"
#include "SkeletalAppearance2.h"
#include "Sphere.h"
#include "SyntheticAnimations.h"
#include "Tag.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace W2001
{
    typedef Synth::IffBuilder Builder;

    inline uint32_t tag(const char *t) { return TAG_STR(t); }
    inline void putTag(Builder &b, const char *t) { b.u32(tag(t)); }

    // ------------------------------------------------------------------------------------------------ playback scripts
    // FORM <tag> { FORM <version> { INFO <payload> } }
    struct Action
    {
        std::vector<uint8_t> bytes;
    };
    template <class F> Action action(const char *actionTag, const char *version, F payload)
    {
        Builder b;
        b.beginForm(actionTag);
        b.beginForm(version);
        b.beginChunk("INFO");
        payload(b);
        b.endChunk();
        b.endForm();
        b.endForm();
        Action a;
        a.bytes = b.bytes();
        return a;
    }

    // the action payloads (the loaders of src/client/game/playback; the versions the shipped scripts use)
    inline Action grlb(int attacker, int defender, const char *hardpointVar, const char *gravityVar, const char *airTimeVar, const char *sitTimeVar, const char *isHitVar,
                       int throwThread, int throwAction, const char *messageVar)
    {
        return action("GRLB", "0001", [&](Builder &b) { b.i16(attacker); b.i16(defender); putTag(b, hardpointVar); putTag(b, gravityVar); putTag(b, airTimeVar);
                                                        putTag(b, sitTimeVar); putTag(b, isHitVar); b.i16(throwThread); b.i16(throwAction); putTag(b, messageVar); });
    }
    inline Action htat(const char *travelTimeVar, const char *startVar, const char *endVar, int attacker, int defender)
    {
        return action("HTAT", "0000", [&](Builder &b) { putTag(b, travelTimeVar); putTag(b, startVar); putTag(b, endVar); b.i16(attacker); b.i16(defender); });
    }
    inline Action wfbo(int attacker, int defender)
    {
        return action("WFBO", "0002", [&](Builder &b) { b.i16(attacker); b.i16(defender); });
    }
    inline Action face(int rotator, int target, const char *speedVar, const char *thresholdVar, const char *timeToLiveVar, const char *snapVar)
    {
        return action("FACE", "0001", [&](Builder &b) { b.i16(rotator); b.i16(target); putTag(b, speedVar); putTag(b, thresholdVar); putTag(b, timeToLiveVar); putTag(b, snapVar); });
    }
    inline Action scal(int actor, int blendMode, const char *targetVar, const char *durationVar)
    {
        return action("SCAL", "0000", [&](Builder &b) { b.i16(actor); b.u8(static_cast<uint32_t>(blendMode)); putTag(b, targetVar); putTag(b, durationVar); });
    }
    inline Action atat(const char *arcTimeVar, const char *distanceVar, const char *heightVar, int attacker, int defender)
    {
        return action("ATAT", "0001", [&](Builder &b) { putTag(b, arcTimeVar); putTag(b, distanceVar); putTag(b, heightVar); b.i16(attacker); b.i16(defender); });
    }
    inline Action alhp(int mover, int aligner, const char *hardpointVar)
    {
        return action("ALHP", "0000", [&](Builder &b) { b.i16(mover); b.i16(aligner); putTag(b, hardpointVar); });
    }
    inline Action tstr(int actor, const char *bitsVar, const char *swooshVar)
    {
        return action("TSTR", "0001", [&](Builder &b) { b.i16(actor); putTag(b, bitsVar); putTag(b, swooshVar); });
    }
    inline Action tstp(int thread, int index)
    {
        return action("TSTP", "0000", [&](Builder &b) { b.i16(thread); b.i16(index); });
    }
    inline Action pska(int actor, const char *animationVar)
    {
        return action("PSKA", "0000", [&](Builder &b) { b.i16(actor); putTag(b, animationVar); b.i16(0); });
    }
    inline Action timr(const char *durationVar)
    {
        return action("TIMR", "0000", [&](Builder &b) { putTag(b, durationVar); });
    }

    struct Pst
    {
        int actors = 2;
        std::vector<std::pair<std::string, std::string> > strings;
        std::vector<std::pair<std::string, float> > floats;
        std::vector<std::pair<std::string, int> > ints;
        std::vector<std::vector<Action> > threads;
    };

    inline std::vector<uint8_t> buildPst(const Pst &p)
    {
        Builder b;
        b.beginForm("PBSC");
        b.beginForm("0002");
        b.beginChunk("INFO");
        b.i16(p.actors);
        for (int i = 0; i < p.actors; ++i)
            b.u8(1);
        b.endChunk();
        b.beginForm("VAR ");
        if (!p.strings.empty())
        {
            b.beginChunk("STRN");
            for (size_t i = 0; i < p.strings.size(); ++i) { putTag(b, p.strings[i].first.c_str()); b.str(p.strings[i].second); }
            b.endChunk();
        }
        if (!p.floats.empty())
        {
            b.beginChunk("FLOT");
            for (size_t i = 0; i < p.floats.size(); ++i) { putTag(b, p.floats[i].first.c_str()); b.f32(p.floats[i].second); }
            b.endChunk();
        }
        if (!p.ints.empty())
        {
            b.beginChunk("INT ");
            for (size_t i = 0; i < p.ints.size(); ++i) { putTag(b, p.ints[i].first.c_str()); b.i32(p.ints[i].second); }
            b.endChunk();
        }
        b.endForm();
        b.beginForm("THDS");
        for (size_t t = 0; t < p.threads.size(); ++t)
        {
            b.beginForm("THRD");
            std::vector<uint8_t> &bytes = b.mutableBytes();
            for (size_t a = 0; a < p.threads[t].size(); ++a)
                bytes.insert(bytes.end(), p.threads[t][a].bytes.begin(), p.threads[t][a].bytes.end());
            b.endForm();
        }
        b.endForm();
        b.endForm();
        b.endForm();
        return b.bytes();
    }

    // a script instance of the synthetic template (the template is fetched by the script; release it after deleting the script)
    struct Script
    {
        PlaybackScriptTemplate *scriptTemplate = nullptr;
        PlaybackScript *script = nullptr;
        ~Script()
        {
            delete script;
            if (scriptTemplate)
                scriptTemplate->release();
        }
    };
    inline void makeScript(Script &s, const Pst &p, const std::vector<Object *> &actors, const char *name = "w20_01/test.pst")
    {
        Iff iff(buildPst(p));
        s.scriptTemplate = new PlaybackScriptTemplate(iff, CrcLowerString(name));
        s.scriptTemplate->fetch();
        s.script = s.scriptTemplate->createPlaybackScript(0, actors);
    }

    // ------------------------------------------------------------------------------------------------ appearances for plain objects
    // an appearance with a sphere / box extent and named hardpoints (Appearance::findHardpoint, slot 14)
    class TestAppearance : public Appearance
    {
    public:
        TestAppearance(const Vector &center, float radius)
            : Appearance(nullptr), m_extent(new BoxExtent(Vector(center.x - radius, center.y - radius, center.z - radius), Vector(center.x + radius, center.y + radius, center.z + radius),
                                                          Sphere(center, radius)))
        {
        }
        virtual ~TestAppearance() { delete m_extent; }
        virtual const Sphere *getSphere() const { return &m_extent->getSphere(); }
        virtual const Extent *getExtent() const { return m_extent; }
        virtual bool findHardpoint(const CrcString &name, Transform &transform) const
        {
            std::map<std::string, Transform>::const_iterator it = m_hardpoints.find(name.getString());
            if (it == m_hardpoints.end())
                return false;
            transform = it->second;
            return true;
        }
        void addHardpoint(const char *name, const Transform &t) { m_hardpoints[name] = t; }

    private:
        BoxExtent *m_extent;
        std::map<std::string, Transform> m_hardpoints;
    };

    // ------------------------------------------------------------------------------------------------ the synthetic skeleton
    // joints: root, hold_r (0.5, 1, 0), lankle (0.1, 0.1, 0), rankle (-0.1, 0.1, 0), hold_l (-0.5, 1, 0) -- all children of the root, identity rotations
    inline std::vector<uint8_t> makeSkeleton()
    {
        Synth::SktSpec s;
        const char *const names[] = { "root", "hold_r", "lankle", "rankle", "hold_l" };
        const Vector positions[] = { Vector(0, 0, 0), Vector(0.5f, 1.0f, 0.0f), Vector(0.1f, 0.1f, 0.0f), Vector(-0.1f, 0.1f, 0.0f), Vector(-0.5f, 1.0f, 0.0f) };
        for (int i = 0; i < 5; ++i)
        {
            s.names.push_back(names[i]);
            s.parents.push_back(i == 0 ? -1 : 0);
            s.pre.push_back(Quaternion::identity);
            s.post.push_back(Quaternion::identity);
            s.bindRot.push_back(Quaternion::identity);
            s.bindTrans.push_back(positions[i]);
            s.order.push_back(0);
        }
        return Synth::buildSktm(s, 2);
    }
    // SMAT 0003 with no meshes and one skeleton
    inline std::vector<uint8_t> makeSkeletalTemplate(const char *skeletonPath)
    {
        Builder w;
        w.beginForm("SMAT");
        w.beginForm("0003");
        w.beginChunk("INFO");
        w.i32(0);
        w.i32(1);
        w.u8(0);
        w.endChunk();
        w.beginChunk("MSGN");
        w.endChunk();
        w.beginChunk("SKTI");
        w.str(skeletonPath);
        w.str("");
        w.endChunk();
        w.endForm();
        w.endForm();
        return w.bytes();
    }

    // the map file system of the skeletal libraries (SkelIff::setFileReader) and of AppearanceTemplateList (FileProvider)
    inline std::map<std::string, std::vector<uint8_t> > &files()
    {
        static std::map<std::string, std::vector<uint8_t> > s_files;
        return s_files;
    }
    inline bool mapReader(const char *path, std::vector<uint8_t> &bytes)
    {
        std::map<std::string, std::vector<uint8_t> >::const_iterator it = files().find(path);
        if (it == files().end())
            return false;
        bytes = it->second;
        return true;
    }
    inline bool mapExists(const char *path) { return files().find(path) != files().end(); }

    inline void registerSyntheticSkeleton()
    {
        files()["appearance/skeleton/w20.skt"] = makeSkeleton();
        files()["appearance/w20_creature.sat"] = makeSkeletalTemplate("appearance/skeleton/w20.skt");
    }

    // a new SkeletalAppearance2 of the synthetic template (its lod built, so the hardpoints answer)
    inline SkeletalAppearance2 *createSkeletal()
    {
        const AppearanceTemplate *const base = AppearanceTemplateList::fetch("appearance/w20_creature.sat");
        if (!base)
            return nullptr;
        SkeletalAppearance2 *const appearance = static_cast<SkeletalAppearance2 *>(base->createAppearance());
        AppearanceTemplateList::release(base);
        return appearance;
    }

    inline bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }
    inline bool sameVector(const Vector &a, const Vector &b) { return sameBits(a.x, b.x) && sameBits(a.y, b.y) && sameBits(a.z, b.z); }
    inline bool sameTransform(const Transform &a, const Transform &b) { return std::memcmp(&a, &b, sizeof(Transform)) == 0; }
}

#endif
