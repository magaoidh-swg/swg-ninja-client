// CuiStringVariablesManager.h -- expands the "%XY" variables of a localized prose string (participant names, pronouns, species, title, digits).
//
#ifndef SWG_CLIENT_CUIGAME_TEXT_CUISTRINGVARIABLESMANAGER_H
#define SWG_CLIENT_CUIGAME_TEXT_CUISTRINGVARIABLESMANAGER_H

#include "CuiStringVariablesData.h"
#include "StringId.h"
#include "Unicode.h"

#include <string>

class CuiStringVariablesManager
{
public:
    // Variable indices (the first member of the table entries).
    enum Variable
    {
        V_name = 0,                    // 'T'
        V_shortName,                   // 'N'
        V_personalSubjectivePronoun,   // 'S'
        V_personalObjectivePronoun,    // 'O'
        V_possessivePronoun,           // 'P'
        V_faction,                     // 'F'
        V_species,                     // 'R'
        V_honorific,                   // 'H'
        V_militaryRank,                // 'M'
        V_title,                       // 'K'
        V_digit,                       // 'D'
        V_none                         // 0xC in the original
    };

    class Host
    {
    public:
        virtual ~Host() {}
        // dynamic_cast<const CreatureObject *>(clientObject); null when it is not a creature
        virtual const void *asCreature(const void *clientObject) = 0;
        // ClientObject::getLocalizedName
        virtual Unicode::String getLocalizedName(const void *clientObject) = 0;
        // CreatureObject gender: 0 male, 1 female, 2 anything else (also: no template)
        virtual int getCreatureGender(const void *creature) = 0;
        // the creature's species string
        virtual Unicode::String getSpeciesString(const void *creature) = 0;
        // GameObjectTypes::getLocalizedName(clientObject->getGameObjectType)
        virtual Unicode::String getGameObjectTypeName(const void *clientObject) = 0;
        // the creature's PlayerObject: false (title untouched) when it has none, else its localized title (+0x414)
        virtual bool getPlayerTitle(const void *creature, Unicode::String &title) = 0;
    };

    static void setHost(Host *host);
    static Host *getHost();

    // the variable of a code character (V_none when unknown)
    static Variable findVariable(Unicode::unicode_char_t code);

    static void process(const Unicode::String &encoded, const CuiStringVariablesData &data, Unicode::String &result);
    static void process(const StringId &stringId, const CuiStringVariablesData &data, Unicode::String &result);
    static void process(const StringId &stringId, const std::string &source, const std::string &target, Unicode::String &result);
    static void process(const StringId &stringId, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other,
                        Unicode::String &result);
    static void process(const StringId &stringId, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other,
                        int digitInteger, float digitFloat, Unicode::String &result);

    // test hook: the three cached pronoun ids (image globals) are forgotten so the next process() looks them up again
    static void resetPronounCache();
};

#endif
