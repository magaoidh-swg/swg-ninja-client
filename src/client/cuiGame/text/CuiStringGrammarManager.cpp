// CuiStringGrammarManager.cpp -- see CuiStringGrammarManager.h.
#include "CuiStringGrammarManager.h"

#include "Fatal.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    CuiStringGrammarManager::Host *s_host = nullptr;

    CuiStringGrammarManager::Host &host()
    {
        if (!s_host)
        {
            std::fputs("CuiStringGrammarManager: no Host installed (CuiStringGrammarManager::setHost)\n", stderr);
            std::abort();
        }
        return *s_host;
    }

    // GrammarGenderId: the names are the table at (-> "None", "Self", "Neuter", "Male", "Female")
    enum GrammarGender { G_None = 0, G_Self = 1, G_Neuter = 2, G_Male = 3, G_Female = 4 };
    const char *const s_genderNames[5] = { "None", "Self", "Neuter", "Male", "Female" };

    // PersonViewer: First 0, Second 1, Third 2 (the strings at "first", "second", "third")
    enum PersonViewer { PV_First = 0, PV_Second = 1, PV_Third = 2 };

    struct GrammarDescriptor
    {
        int person;
        int object;
        int subject;
    };

    bool operator==(const GrammarDescriptor &lhs, const GrammarDescriptor &rhs)
    {
        return rhs.person == lhs.person && rhs.object == lhs.object && rhs.subject == lhs.subject;
    }

    // the table at (39 entries x 16 bytes, read from the image): { person, object, subject, string-line index }
    struct SocialMessageMapping
    {
        GrammarDescriptor id;
        unsigned int line;
    };
    const SocialMessageMapping s_socialMapping[39] = {
        { { 0, 2, 0 }, 5 },  { { 0, 3, 0 }, 6 },  { { 0, 4, 0 }, 7 },  { { 2, 2, 0 }, 8 },  { { 2, 3, 0 }, 9 },  { { 2, 4, 0 }, 10 },
        { { 0, 2, 1 }, 11 }, { { 0, 3, 1 }, 12 }, { { 0, 4, 1 }, 13 }, { { 2, 2, 1 }, 14 }, { { 2, 3, 1 }, 15 }, { { 2, 4, 1 }, 16 },
        { { 0, 2, 2 }, 17 }, { { 0, 2, 3 }, 18 }, { { 0, 2, 4 }, 19 }, { { 0, 3, 2 }, 20 }, { { 0, 3, 3 }, 21 }, { { 0, 3, 4 }, 22 },
        { { 0, 3, 2 }, 23 }, { { 0, 3, 3 }, 24 }, { { 0, 3, 4 }, 25 }, { { 2, 2, 2 }, 26 }, { { 2, 2, 3 }, 27 }, { { 2, 2, 4 }, 28 },
        { { 2, 2, 2 }, 29 }, { { 2, 2, 3 }, 30 }, { { 2, 2, 4 }, 31 }, { { 2, 2, 2 }, 32 }, { { 2, 2, 3 }, 33 }, { { 2, 2, 4 }, 34 },
        { { 1, 2, 2 }, 35 }, { { 1, 2, 3 }, 36 }, { { 1, 2, 4 }, 37 }, { { 1, 2, 2 }, 38 }, { { 1, 2, 3 }, 39 }, { { 1, 2, 4 }, 40 },
        { { 1, 2, 2 }, 41 }, { { 1, 2, 3 }, 42 }, { { 1, 2, 4 }, 43 },
    };

    // the first mapping entry equal to the descriptor supplies the line; false for no entry, '~' or '\n' lines
    bool getRawSocialMessage(const LocalizedString &locstr, const GrammarDescriptor &id, Unicode::String &result)
    {
        size_t i = 0;
        for (; i < 39; ++i)
        {
            if (s_socialMapping[i].id == id)
                break;
        }
        if (i == 39)
            return false;
        result = locstr.getStringLine(s_socialMapping[i].line);
        const Unicode::unicode_char_t first = result.empty() ? 0 : result[0];   // the original reads the terminator of an empty string
        return first != '~' && first != '\n';
    }
}

void CuiStringGrammarManager::setHost(Host *h) { s_host = h; }
CuiStringGrammarManager::Host *CuiStringGrammarManager::getHost() { return s_host; }

bool CuiStringGrammarManager::getRawMessage(const StringId &id, const void *source, const void *target, Unicode::String &result)
{
    LocalizedStringTable *const table = LocalizationManager::getManager().fetchStringTable(id.getTable());
    if (!table)
    {
        Warning("CuiStringGrammarManager:: No string table for grammar entry %s.", id.getDebugString().c_str());
        return false;
    }

    bool retval = false;

    // name -> id (0 when unknown), id -> LocalizedString
    const LocalizedStringTable::NameMap_t::const_iterator named = table->getNameMap().find(id.getText());
    const LocalizedString::id_type stringIdNumber = named == table->getNameMap().end() ? 0 : named->second;
    const LocalizedStringTable::Map_t::const_iterator found = table->getMap().find(stringIdNumber);
    const LocalizedString *const locstr = found == table->getMap().end() ? nullptr : found->second;

    if (!locstr)
        Warning("CuiStringGrammarManager:: No string entry in table for grammar entry %s.", id.getDebugString().c_str());
    else
    {
        retval = getRawMessage(*locstr, source, target, result);
        if (!retval)
            Warning("CuiStringGrammarManager:: raw message retrieval failed for %s.", id.getDebugString().c_str());
    }

    LocalizationManager::getManager().releaseStringTable(table);
    return retval;
}

bool CuiStringGrammarManager::getRawMessage(const LocalizedString &locstr, const void *source, const void *target, Unicode::String &result)
{
    const void *const player = host().getClientPlayer();
    if (!player)
        return false;

    GrammarDescriptor id;
    id.person = source == player ? PV_First : (target == player ? PV_Second : PV_Third);
    id.object = G_Male;
    id.subject = target ? (target == source ? G_Self : G_Male) : G_None;
    const GrammarDescriptor originalId = id;

    for (;;)
    {
        if (getRawSocialMessage(locstr, id, result))
            return true;

        if (id.subject == G_Female || id.subject == G_Male)
            id.subject = G_Neuter;
        else if (id.object == G_Female || id.object == G_Male)
            id.object = G_Neuter;
        else
        {
            Warning("CuiStringGrammarManager:: No string or fallbacks for grammar entry %s. for %s POV object=%s, subject=%s, original object=%s, subject=%s",
                    Unicode::wideToNarrow(locstr.getStringLine(0)).c_str(), id.person == PV_First ? "first" : (id.person == PV_Second ? "second" : "third"),
                    s_genderNames[id.object], s_genderNames[id.subject], s_genderNames[originalId.object], s_genderNames[originalId.subject]);
            return false;
        }
    }
}
