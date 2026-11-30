// CuiStringGrammarManager.h -- picks the "social" variant of a prose string (who is speaking to whom) out of a grammar string-table entry.
//
#ifndef SWG_CLIENT_CUIGAME_TEXT_CUISTRINGGRAMMARMANAGER_H
#define SWG_CLIENT_CUIGAME_TEXT_CUISTRINGGRAMMARMANAGER_H

#include "Unicode.h"

class LocalizedString;
class StringId;

class CuiStringGrammarManager
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        // Game::getClientPlayer: the player ClientObject, null before one exists
        virtual const void *getClientPlayer() = 0;
    };

    static void setHost(Host *host);
    static Host *getHost();

    static bool getRawMessage(const StringId &id, const void *source, const void *target, Unicode::String &result);
    static bool getRawMessage(const LocalizedString &locstr, const void *source, const void *target, Unicode::String &result);
};

#endif
