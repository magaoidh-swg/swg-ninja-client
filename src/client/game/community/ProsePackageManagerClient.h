// ProsePackageManagerClient.h -- turns the ProsePackages carried in the out-of-band data of a chat / mail / system message into display text.
//
//
// appendTranslation: source / target / other = the objects of actor / target / other id; a name is the participant's string when it is not empty, else its
// StringId localized when that StringId is valid, else empty; digit_i / digit_f = the package's digits.  With complexGrammar the raw text comes from
// processed stays EMPTY, so a complex-grammar package contributes an empty text (true) when the grammar lookup succeeds and fails with the Warning
// "ProsePackageManagerClient unable to find appropriate string" (false, result untouched) when it does not.  Without complexGrammar the raw text is the
// StringId localized.  The raw text is run through CuiStringVariablesManager::process and the outcome is APPENDED to result.
//
// appendAllProsePackages: OutOfBandPackager::unpack(oob, OT_prosePackage, all); an entry takes part when positionStart >= positionEnd (no
// range) or positionStart <= position < positionEnd; takes part => a '\n' is appended first when result is not empty, then appendTranslation, count++.
// Every ProsePackage and every OutOfBand entry is deleted (OutOfBand<>'s destructor does not delete the payload in the original, so both are deleted
// here, as the original code does).  Returns the number of packages used.
//
// Seams (the Host): NetworkIdManager::getObjectById, CuiStringGrammarManager::getRawMessage and CuiStringVariablesManager::process (user interface).
#ifndef SWG_CLIENT_GAME_COMMUNITY_PROSEPACKAGEMANAGERCLIENT_H
#define SWG_CLIENT_GAME_COMMUNITY_PROSEPACKAGEMANAGERCLIENT_H

#include "CuiStringVariablesData.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

class ProsePackage;

class ProsePackageManagerClient
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        virtual void *getObjectById(const NetworkId &id) = 0;     // NetworkIdManager::getObjectById, null when unknown
        // CuiStringGrammarManager::getRawMessage: the raw (grammar) text of the StringId for the source / target objects
        virtual bool getRawMessage(const StringId &stringId, void *source, void *target, Unicode::String &raw) = 0;
        // CuiStringVariablesManager::process: replaces the %xx variables of raw; the result replaces the previous contents of the output
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &variables) = 0;
    };

    static void setHost(Host *host);
    static Host *getHost();

    static bool appendTranslation(const ProsePackage &pp, Unicode::String &result);
    static int appendAllProsePackages(const Unicode::String &oob, Unicode::String &result, int positionStart, int positionEnd);

private:
    ProsePackageManagerClient();
};

#endif
