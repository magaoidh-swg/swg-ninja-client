#include "clientGraphics/GraphicsOptionTags.h"
#include "ConfigFile.h"

#include <cstring>
#include <map>

namespace
{
    std::map<Tag, bool> s_map;     // static initialiser, destructor registered via atexit

    // lookup, inserting `true` when absent
    bool &findOrCreate(Tag option)
    {
        std::map<Tag, bool>::iterator i = s_map.find(option);
        if (i == s_map.end())
            i = s_map.insert(std::make_pair(option, true)).first;
        return i->second;
    }
}

// ConfigFile::Key::getAsTag: chars beyond the string end are ' '; each char is sign-extended (so bytes >= 0x80 smear into
// the upper bytes of the tag, exactly like the original).
Tag GraphicsOptionTags::stringToTag(const char *string)
{
    const int length = static_cast<int>(std::strlen(string));
    uint32_t tag = 0;
    for (int i = 0; i < 4; ++i)
    {
        const char c = (i < length) ? string[i] : ' ';
        tag = (tag << 8) | static_cast<uint32_t>(static_cast<int>(c));
    }
    return tag;
}

// for every value of [ClientGraphics] disableOptionTag: set(tag, false)
void GraphicsOptionTags::install(const ConfigFile &config)
{
    const std::vector<std::string> values = config.getValues("ClientGraphics", "disableOptionTag");
    for (size_t i = 0; i < values.size(); ++i)
        set(stringToTag(values[i].c_str()), false);
}

void GraphicsOptionTags::remove()
{
    s_map.clear();
}

void GraphicsOptionTags::set(Tag option, bool enabled)
{
    s_map[option] = enabled;
}

bool GraphicsOptionTags::get(Tag option)
{
    return findOrCreate(option);
}

void GraphicsOptionTags::toggle(Tag option)
{
    bool &value = findOrCreate(option);
    value = !value;
}

// the original discards the result: it is only used to instantiate/force the entry
bool *GraphicsOptionTags::find(Tag option)
{
    return &findOrCreate(option);
}
