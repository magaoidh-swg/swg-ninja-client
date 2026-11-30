#include "CuiStringVariablesManager.h"

#include "Fatal.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    CuiStringVariablesManager::Host *s_host = nullptr;

    CuiStringVariablesManager::Host &host()
    {
        if (!s_host)
        {
            std::fputs("CuiStringVariablesManager: no Host installed (CuiStringVariablesManager::setHost)\n", stderr);
            std::abort();
        }
        return *s_host;
    }

    // the table: { variable, code character }
    struct VariableCharacter
    {
        CuiStringVariablesManager::Variable variable;
        Unicode::unicode_char_t code;
    };
    const VariableCharacter s_variableCharacters[11] = {
        { CuiStringVariablesManager::V_name, 'T' },
        { CuiStringVariablesManager::V_shortName, 'N' },
        { CuiStringVariablesManager::V_personalSubjectivePronoun, 'S' },
        { CuiStringVariablesManager::V_personalObjectivePronoun, 'O' },
        { CuiStringVariablesManager::V_possessivePronoun, 'P' },
        { CuiStringVariablesManager::V_faction, 'F' },
        { CuiStringVariablesManager::V_species, 'R' },
        { CuiStringVariablesManager::V_honorific, 'H' },
        { CuiStringVariablesManager::V_militaryRank, 'M' },
        { CuiStringVariablesManager::V_title, 'K' },
        { CuiStringVariablesManager::V_digit, 'D' },
    };

    // the cached pronoun ids: image globals, names
    LocalizedString::id_type s_objectivePronounId = 0;
    LocalizedString::id_type s_subjectivePronounId = 0;
    LocalizedString::id_type s_possessivePronounId = 0;

    // a table's `name -> id` lookup, 0 when the name is unknown
    LocalizedString::id_type findId(const LocalizedStringTable &table, const char *name)
    {
        const LocalizedStringTable::NameMap_t::const_iterator it = table.getNameMap().find(name);
        return it == table.getNameMap().end() ? 0 : it->second;
    }

    // the table's id -> LocalizedString lookup; null when there is none
    const LocalizedString *findString(const LocalizedStringTable &table, LocalizedString::id_type id)
    {
        const LocalizedStringTable::Map_t::const_iterator it = table.getMap().find(id);
        return it == table.getMap().end() ? nullptr : it->second;
    }

    // the line of a pronoun table entry chosen by the participant's gender: 0 neuter, 1 male, 2 female
    void appendPronoun(Unicode::String &result, const LocalizedStringTable &table, LocalizedString::id_type id, const void *creature)
    {
        const LocalizedString *const locstr = findString(table, id);
        if (!locstr)
            return;
        size_t line = 0;
        if (creature)
        {
            if (s_host->getCreatureGender(creature) == 0)
                line = 1;
            else if (s_host->getCreatureGender(creature) == 1)
                line = 2;
        }
        result += locstr->getStringLine(line);
    }
}

void CuiStringVariablesManager::setHost(Host *h) { s_host = h; }
CuiStringVariablesManager::Host *CuiStringVariablesManager::getHost() { return s_host; }

void CuiStringVariablesManager::resetPronounCache()
{
    s_objectivePronounId = 0;
    s_subjectivePronounId = 0;
    s_possessivePronounId = 0;
}

CuiStringVariablesManager::Variable CuiStringVariablesManager::findVariable(Unicode::unicode_char_t code)
{
    for (size_t i = 0; i < 11; ++i)
    {
        if (s_variableCharacters[i].code == code)
            return s_variableCharacters[i].variable;
    }
    return V_none;
}

void CuiStringVariablesManager::process(const Unicode::String &encoded, const CuiStringVariablesData &data, Unicode::String &result)
{
    LocalizedStringTable *const grammarTable = LocalizationManager::getManager().fetchStringTable("grammar");
    if (!grammarTable)
        Warning("No grammar table");
    else
    {
        if (s_objectivePronounId == 0)
            s_objectivePronounId = findId(*grammarTable, "pronoun_objective");
        if (s_subjectivePronounId == 0)
            s_subjectivePronounId = findId(*grammarTable, "pronoun_subjective");
        if (s_possessivePronounId == 0)
            s_possessivePronounId = findId(*grammarTable, "pronoun_possessive");
    }

    result.clear();

    const size_t encodedLength = encoded.size();
    size_t pos = 0;
    while (pos < encoded.size())
    {
        // the next '%' that leaves at least two more characters
        const size_t next = encoded.find(static_cast<Unicode::unicode_char_t>('%'), pos);
        if (next == Unicode::String::npos || (encodedLength - next) < 3)
            break;

        if (next != 0)
            result += encoded.substr(pos, next - pos);

        const Unicode::String code3(encoded.substr(next, 3));
        const Unicode::unicode_char_t variableCode = encoded[next + 1];
        const Variable variable = findVariable(variableCode);
        if (variable == V_none)
        {
            Warning("CuiStringVariablesManager: Invalid grammar element code '%c' (in '%s') for message [%s]", static_cast<unsigned>(variableCode),
                    Unicode::wideToNarrow(code3).c_str(), Unicode::wideToNarrow(encoded).c_str());
            result += code3;
            pos = next + 3;
            continue;
        }

        const Unicode::unicode_char_t participantCode = encoded[next + 2];
        const void *participant = nullptr;
        Unicode::String participantName;
        if (participantCode == 'U')
        {
            participant = data.source;
            participantName = StringId::decodeString(data.sourceName);
        }
        else if (participantCode == 'T')
        {
            participant = data.target;
            participantName = StringId::decodeString(data.targetName);
        }
        else if (participantCode == 'O')
        {
            participant = data.other;
            participantName = StringId::decodeString(data.otherName);
        }
        else if (variable != V_digit)
        {
            Warning("CuiStringVariablesManager: Invalid participant code '%c' (in '%s') for message [%s]", static_cast<unsigned>(participantCode),
                    Unicode::wideToNarrow(code3).c_str(), Unicode::wideToNarrow(encoded).c_str());
        }

        // no participant and no name to show (the original tests the name only when there is no participant object)
        if (!participant && participantName.empty() && variable != V_digit)
        {
            result += code3;
            pos = next + 3;
            continue;
        }

        const void *const creature = participant ? host().asCreature(participant) : nullptr;

        switch (variable)
        {
        case V_name:
            if (participant)
                result += host().getLocalizedName(participant);
            else
                result += participantName;
            break;

        case V_shortName:
        {
            Unicode::String longName;
            if (participant)
                longName = host().getLocalizedName(participant);
            else
                longName = participantName;
            Unicode::String firstPart;
            size_t endpos = 0;
            if (Unicode::getFirstToken(longName, 0, endpos, firstPart, Unicode::whitespace))
                result += firstPart;
            else
                Warning("bad tokenizing name %s", Unicode::wideToNarrow(longName).c_str());
            break;
        }

        case V_personalSubjectivePronoun:
            if (grammarTable)
                appendPronoun(result, *grammarTable, s_subjectivePronounId, creature);
            else
                result += code3;
            break;

        case V_personalObjectivePronoun:
            if (grammarTable)
                appendPronoun(result, *grammarTable, s_objectivePronounId, creature);
            else
                result += code3;
            break;

        case V_possessivePronoun:
            if (grammarTable)
                appendPronoun(result, *grammarTable, s_possessivePronounId, creature);
            else
                result += code3;
            break;

        case V_species:
            if (creature)
                result += host().getSpeciesString(creature);
            else if (participant)
                result += host().getGameObjectTypeName(participant);
            break;

        case V_title:
            if (creature)
            {
                Unicode::String title;
                if (host().getPlayerTitle(creature, title))
                    result += title;
            }
            break;

        case V_digit:
        {
            UIString formatted;
            if (participantCode == 'I')
                UIUtils::FormatInteger(formatted, data.digit_i);
            else if (participantCode == 'F')
                UIUtils::FormatFloat(formatted, data.digit_f);
            else
            {
                Warning("Unknown digit code: '%c'", static_cast<int>(static_cast<char>(participantCode)));
                result += code3;
            }
            const Unicode::String field(formatted.begin(), formatted.end());   // UIString and Unicode::String are both UTF-16 unit strings
            result += field;
            break;
        }

        default:   // faction, honorific, military rank: not displayed
            break;
        }

        pos = next + 3;
    }

    // whatever is left
    result += encoded.substr(pos);

    if (grammarTable)
        LocalizationManager::getManager().releaseStringTable(grammarTable);
}

void CuiStringVariablesManager::process(const StringId &stringId, const CuiStringVariablesData &data, Unicode::String &result)
{
    const Unicode::String encoded = stringId.localize();
    process(encoded, data, result);
}

void CuiStringVariablesManager::process(const StringId &stringId, const std::string &source, const std::string &target, Unicode::String &result)
{
    const Unicode::String other;
    process(stringId, Unicode::narrowToWide(source), Unicode::narrowToWide(target), other, result);
}

void CuiStringVariablesManager::process(const StringId &stringId, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other,
                                        Unicode::String &result)
{
    process(stringId, source, target, other, 0, 0.0f, result);
}

void CuiStringVariablesManager::process(const StringId &stringId, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other,
                                        int digitInteger, float digitFloat, Unicode::String &result)
{
    CuiStringVariablesData data;
    data.sourceName = source;
    data.targetName = target;
    data.otherName = other;
    data.digit_i = digitInteger;
    data.digit_f = digitFloat;
    process(stringId, data, result);
}
