// TextManager.h -- chat profanity filter (datatables/chat/profanity_filter.iff).
//
#ifndef SWG_SHARED_GAME_PACKAGING_TEXTMANAGER_H
#define SWG_SHARED_GAME_PACKAGING_TEXTMANAGER_H

#include "Unicode.h"

class TextManager
{
public:
    static void install();
    static void remove();                                                        // private in the original; the exit chain calls it
    static bool isInstalled();

    static Unicode::String filterText(const Unicode::String &text);
    static bool isAppropriateText(const Unicode::String &text);

    // test seams (not in the original)
    typedef int (*RandomSource)();
    static void setRandomSource(RandomSource source);                            // nullptr restores the CRT rand()
    static int getCussWordCount();

private:
    TextManager();
    ~TextManager();
};

#endif
