#pragma once
// SyntheticTables.h -- hand-built DataTable files for the paths the real client assets never take (shared by several test directories).
// Layout of the files follows tests/datatable/TestSupport.h (FORM DTII / 0001 / COLS, TYPE, ROWS).
#include "TestSupport.h"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace SyntheticTables
{
    inline std::string skillTable(const std::vector<std::vector<std::string> > &rows)
    {
        static const char *names[23] = { "NAME", "PARENT", "GRAPH_TYPE", "GOD_ONLY", "IS_TITLE", "IS_PROFESSION", "IS_HIDDEN", "MONEY_REQUIRED", "POINTS_REQUIRED",
            "SKILLS_REQUIRED_COUNT", "SKILLS_REQUIRED", "PRECLUSION_SKILLS", "XP_TYPE", "XP_COST", "XP_CAP", "MISSIONS_REQUIRED", "APPRENTICESHIPS_REQUIRED",
            "SPECIES_REQUIRED", "JEDI_STATE_REQUIRED", "COMMANDS", "SKILL_MODS", "SCHEMATICS_GRANTED", "SCHEMATICS_REVOKED" };
        static const bool isStr[23] = { true, true, false, false, false, false, false, false, false, false, true, true, true, false, false, true, false, true, false, true, true, true, true };
        std::string colsP; iffw::le32(colsP, 23); for (int i = 0; i < 23; ++i) iffw::cstr(colsP, names[i]);
        std::string typeP;
        for (int i = 0; i < 23; ++i) iffw::cstr(typeP, isStr[i] ? "s" : "i");
        std::string rowsP; iffw::le32(rowsP, (uint32_t)rows.size());
        for (size_t r = 0; r < rows.size(); ++r)
            for (int c = 0; c < 23; ++c)
            {
                const std::string v = c < (int)rows[r].size() ? rows[r][c] : std::string();
                if (isStr[c]) iffw::cstr(rowsP, v); else iffw::le32(rowsP, (uint32_t)atoi(v.c_str()));
            }
        return iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", colsP) + iffw::chunk("TYPE", typeP) + iffw::chunk("ROWS", rowsP)));
    }

    // generic 0001 table with the given column names / type specs and rows of already-encoded cell strings
    inline std::string table(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP; iffw::le32(colsP, (uint32_t)cols.size()); for (size_t i = 0; i < cols.size(); ++i) iffw::cstr(colsP, cols[i]);
        std::string typeP; for (size_t i = 0; i < types.size(); ++i) iffw::cstr(typeP, types[i]);
        std::string rowsP; iffw::le32(rowsP, (uint32_t)rows.size());
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                if (types[c][0] == 's') iffw::cstr(rowsP, v);
                else if (types[c][0] == 'f') { float f = (float)atof(v.c_str()); iffw::lef(rowsP, f); }
                else iffw::le32(rowsP, (uint32_t)atoi(v.c_str()));
            }
        return iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", colsP) + iffw::chunk("TYPE", typeP) + iffw::chunk("ROWS", rowsP)));
    }

    // alpha: profession/title with every kind of cell; beta: bad prerequisites + count clamp; gamma: xp cost without a type, negative count;
    // a duplicate "alpha" row (never used: the first row wins), an unloadable name, an unknown parent.
    inline void addSkillTables(std::map<std::string, std::string> &files)
    {
        std::vector<std::vector<std::string> > rows;
        #define SROW(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 23)); }
        //   NAME        PARENT   GRAPH GOD TITLE PROF HID MONEY PTS CNT REQ                 PRECL    XPT       COST CAP MISSIONS APPR SPECIES         JEDI CMDS        MODS                      GRANT    REVOKE
        SROW("alpha",    "",      "1",  "0", "1",  "1", "0", "100", "7", "0",  "",                "",      "combat", "10", "20", "m2,m1", "3", "human,wookiee", "2", "zz,aa,mm",  "agility=5,bad,hp=-3,x=", "s2,s1", "r1")
        SROW("beta",     "alpha", "2",  "1", "0",  "0", "1", "0",   "0", "5",  "alpha,ghost,gamma", "alpha", "combat", "0",  "0",  "",      "0", "",              "0", "",          "",                       "",      "")
        SROW("gamma",    "alpha", "0",  "0", "0",  "0", "0", "0",   "0", "-1", "",                "ghost", "",       "5",  "0",  "",      "0", "",              "0", "",          "",                       "",      "")
        SROW("alpha",    "beta",  "9",  "0", "0",  "0", "0", "0",   "0", "0",  "",                "",      "",       "0",  "0",  "",      "0", "",              "0", "",          "",                       "",      "")
        SROW("Bad Name", "",      "0",  "0", "0",  "0", "0", "0",   "0", "0",  "",                "",      "",       "0",  "0",  "",      "0", "",              "0", "",          "",                       "",      "")
        SROW("delta",    "nosuchparent", "0", "0", "0", "0", "0", "0", "0", "0", "",            "",      "",       "0",  "0",  "",      "0", "",              "0", "",          "",                       "",      "")
        #undef SROW
        files["datatables/skill/skills.iff"] = skillTable(rows);

        std::vector<std::string> cols, types;
        cols.push_back("xp_type"); cols.push_back("limit"); types.push_back("s"); types.push_back("i");
        std::vector<std::vector<std::string> > xp;
        const char *n[] = { "combat", "", "combat", "crafting", "end", "late" };
        const char *v[] = { "100", "5", "999", "200", "7", "8" };
        for (int i = 0; i < 6; ++i) { std::vector<std::string> row; row.push_back(n[i]); row.push_back(v[i]); xp.push_back(row); }
        files["datatables/skill/xp_limits.iff"] = table(cols, types, xp);
    }
}
