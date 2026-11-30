// StateGraphSynth.h -- TEST-ONLY generators of synthetic .ash / .lat IFF files from structured specifications.
//
// The spec structs are the oracle of the unit test: the loaders are checked against the specification that produced the bytes.  The byte layouts written here
// follow the formats the original's loaders read (ASH 0000, 0001, 0002; STAT; AGRP; ACTN; MVAC; LINK; LATT).
#ifndef SWG_TESTS_STATEGRAPHSYNTH_H
#define SWG_TESTS_STATEGRAPHSYNTH_H

#include "SyntheticAnimations.h"

#include <string>
#include <vector>

namespace StateSynth
{
    using Synth::IffBuilder;

    struct ActionSpec
    {
        std::string name;
        std::string logical;        // logical animation name (versions 1/2: written inline; version 0: index into the table)
        bool        hide = false;
        bool        add = false;
        bool        movement = false;      // MVAC: two ACTN (zero speed = this, speed = `speed*`)
        std::string speedName, speedLogical;
        bool        speedHide = false, speedAdd = false;
        bool        omitAdd = false;           // versions 0/1: the "apply as add" byte is optional (written only when the chunk has more data)
    };

    struct GroupSpec
    {
        std::string             name;
        std::vector<ActionSpec> actions;
    };

    struct LinkSpec
    {
        std::vector<std::string> path;
        bool                     play = false;
        std::string              logical;
    };

    struct StateSpec
    {
        std::string             name;
        std::string             logical;
        bool                    hasLoca = false;
        std::vector<ActionSpec> actions;
        bool                    hasActs = false;
        std::vector<int>        granted, denied;
        bool                    hasGranted = false, hasDenied = false;
        std::vector<LinkSpec>   links;
        bool                    hasLnks = false;
        std::vector<StateSpec>  children;
        bool                    hasChld = false;
    };

    struct AshSpec
    {
        int                      version = 2;
        std::vector<std::string> logicalNames;      // versions 0/1 LANS table
        bool                     hasLans = false;
        std::vector<GroupSpec>   groups;
        bool                     hasAgps = false;
        StateSpec                root;
    };

    inline int indexOf(const std::vector<std::string> &names, const std::string &n)
    {
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == n)
                return static_cast<int>(i);
        return -1;
    }

    inline void writeActn(IffBuilder &w, const std::string &name, const std::string &logical, bool hide, bool add, int version, const std::vector<std::string> &table, bool writeAdd = true)
    {
        w.beginChunk("ACTN");
        w.str(name);
        if (version >= 2)
            w.str(logical);
        else
            w.i16(indexOf(table, logical));
        w.u8(hide ? 1 : 0);
        if (version >= 2 || writeAdd)
            w.u8(add ? 1 : 0);
        w.endChunk();
    }

    inline void writeAction(IffBuilder &w, const ActionSpec &a, int version, const std::vector<std::string> &table, bool writeAdd = true)
    {
        writeAdd = writeAdd && !a.omitAdd;
        if (!a.movement)
        {
            writeActn(w, a.name, a.logical, a.hide, a.add, version, table, writeAdd);
            return;
        }
        w.beginForm("MVAC");
        writeActn(w, a.name, a.logical, a.hide, a.add, version, table, writeAdd);
        writeActn(w, a.speedName, a.speedLogical, a.speedHide, a.speedAdd, version, table, writeAdd);
        w.endForm();
    }

    inline void writeState(IffBuilder &w, const StateSpec &s, int version, const std::vector<std::string> &table)
    {
        w.beginForm("STAT");
        w.beginChunk("INFO");
        w.str(s.name);
        if (version >= 2)
            w.str(s.logical);
        else
            w.i16(indexOf(table, s.logical));
        w.endChunk();
        if (s.hasLoca && version < 2)
        {
            w.beginChunk("LOCA");
            w.i16(7);
            w.endChunk();
        }
        if (s.hasActs)
        {
            w.beginForm("ACTS");
            w.beginChunk("INFO");
            w.i16(static_cast<int>(s.actions.size()));
            w.endChunk();
            for (size_t i = 0; i < s.actions.size(); ++i)
                writeAction(w, s.actions[i], version, table);
            w.endForm();
        }
        if (s.hasGranted)
        {
            w.beginChunk("GAGR");
            w.i16(static_cast<int>(s.granted.size()));
            for (size_t i = 0; i < s.granted.size(); ++i)
                w.i16(s.granted[i]);
            w.endChunk();
        }
        if (s.hasDenied)
        {
            w.beginChunk("DAGR");
            w.i16(static_cast<int>(s.denied.size()));
            for (size_t i = 0; i < s.denied.size(); ++i)
                w.i16(s.denied[i]);
            w.endChunk();
        }
        if (s.hasLnks)
        {
            w.beginForm("LNKS");
            w.beginChunk("INFO");
            w.i16(static_cast<int>(s.links.size()));
            w.endChunk();
            for (size_t i = 0; i < s.links.size(); ++i)
            {
                const LinkSpec &l = s.links[i];
                w.beginChunk("LINK");
                w.i16(static_cast<int>(l.path.size()));
                for (size_t p = 0; p < l.path.size(); ++p)
                    w.str(l.path[p]);
                w.u8(l.play ? 1 : 0);
                if (version >= 2)
                    w.str(l.logical);
                else
                    w.i16(l.play ? indexOf(table, l.logical) : 0);
                w.endChunk();
            }
            w.endForm();
        }
        if (s.hasChld)
        {
            w.beginForm("CHLD");
            w.beginChunk("INFO");
            w.i16(static_cast<int>(s.children.size()));
            w.endChunk();
            for (size_t i = 0; i < s.children.size(); ++i)
                writeState(w, s.children[i], version, table);
            w.endForm();
        }
        w.endForm();
    }

    inline void writeGroup(IffBuilder &w, const GroupSpec &g, int version, const std::vector<std::string> &table)
    {
        w.beginForm("AGRP");
        w.beginChunk("INFO");
        w.str(g.name);
        w.i16(static_cast<int>(g.actions.size()));
        w.endChunk();
        for (size_t i = 0; i < g.actions.size(); ++i)
            writeAction(w, g.actions[i], version, table);
        w.endForm();
    }

    inline std::vector<uint8_t> buildAsh(const AshSpec &s)
    {
        IffBuilder w;
        w.beginForm("ASHT");
        w.beginForm(s.version == 0 ? "0000" : s.version == 1 ? "0001" : "0002");
        if (s.version < 2 && s.hasLans)
        {
            w.beginChunk("LANS");
            w.i16(static_cast<int>(s.logicalNames.size()));
            for (size_t i = 0; i < s.logicalNames.size(); ++i)
                w.str(s.logicalNames[i]);
            w.endChunk();
        }
        if (s.hasAgps)
        {
            w.beginForm("AGPS");
            w.beginChunk("INFO");
            w.i16(static_cast<int>(s.groups.size()));
            w.endChunk();
            for (size_t i = 0; i < s.groups.size(); ++i)
                writeGroup(w, s.groups[i], s.version, s.logicalNames);
            w.endForm();
        }
        writeState(w, s.root, s.version, s.logicalNames);
        w.endForm();
        w.endForm();
        return w.bytes();
    }

    struct LatEntrySpec
    {
        std::string          name;
        std::vector<uint8_t> animationForm;     // complete FORM KFAT / CKAT bytes
        std::string          nameReference;     // when not empty: a NAME chunk referencing an animation file instead of the embedded form
    };

    inline std::vector<uint8_t> buildLat(const std::string &ashPath, const std::vector<LatEntrySpec> &entries)
    {
        IffBuilder w;
        w.beginForm("LATT");
        w.beginForm("0000");
        w.beginChunk("INFO");
        w.str(ashPath);
        w.i16(static_cast<int>(entries.size()));
        w.endChunk();
        for (size_t i = 0; i < entries.size(); ++i)
        {
            w.beginForm("ANIM");
            w.beginChunk("INFO");
            w.str(entries[i].name);
            w.endChunk();
            if (!entries[i].nameReference.empty())
            {
                w.beginChunk("NAME");
                w.str(entries[i].nameReference);
                w.endChunk();
            }
            else
            {
                std::vector<uint8_t> &b = w.mutableBytes();
                b.insert(b.end(), entries[i].animationForm.begin(), entries[i].animationForm.end());
            }
            w.endForm();
        }
        w.endForm();
        w.endForm();
        return w.bytes();
    }
}

#endif
