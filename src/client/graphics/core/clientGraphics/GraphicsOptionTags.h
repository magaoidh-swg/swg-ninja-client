// install, set, findOrCreate, get, toggle, find
// GraphicsOptionTags.h -- a map<Tag,bool> of feature switches (default true) that data files test, e.g. 'DOT3' (bump-mapped vertex
// formats), 'DX8 ' / 'DX9 ' (set by Graphics::install). [ClientGraphics] disableOptionTag=XXXX (repeatable) switches tags off.
#ifndef SWG_CLIENT_GRAPHICS_CORE_GRAPHICSOPTIONTAGS_H
#define SWG_CLIENT_GRAPHICS_CORE_GRAPHICSOPTIONTAGS_H

#include "Tag.h"

class ConfigFile;

class GraphicsOptionTags
{
public:
    // The original reads the global ConfigFile; this repository's ConfigFile is an instance.
    static void install(const ConfigFile &config);
    static void remove();                            // test/reset helper (the original never clears the map; static destructor)

    static void set(Tag option, bool enabled);
    static bool get(Tag option);                     // creates the entry as `true` when unknown
    static void toggle(Tag option);
    static bool *find(Tag option);

    // ConfigFile::Key::getAsTag conversion: first four characters, padded with ' ', each added as a SIGNED char.
    static Tag stringToTag(const char *string);

private:
    GraphicsOptionTags();
};

#endif
