// BoundConfigFile.cpp -- see BoundConfigFile.h for the list of deliberate deviations.
#include "BoundConfigFile.h"

#include "ExitChain.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace residual
{
    namespace
    {
        BoundConfigFile::WarningSink s_warningSink = nullptr;

        void warn(const std::string &text)
        {
            if (s_warningSink)
                s_warningSink(text.c_str());
        }

        // _isspace: the C locale flag _SPACE (9..13, 32).  DEVIATION for bytes >= 0x80: the original passes the SIGN-EXTENDED char and
        // reads _pctype[-128..-1], i.e. CRT data in front of the _ctype table (in the file image 0x83, 0x84, 0x9d, 0x9e, 0xad, 0xae, 0xb6, 0xbe and
        // 0xfb..0xfe happen to have bit 8 set there); this class treats every byte >= 0x80 as a non-blank, as the "C" locale defines it
        // (ConfigFile text is ASCII in practice; the differential test does not generate such bytes)
        bool isBlank(char c)
        {
            const unsigned char u = static_cast<unsigned char>(c);
            return u == ' ' || (u >= 9 && u <= 13);
        }

        std::string slice(const char *begin, const char *end)
        {
            return std::string(begin, static_cast<std::size_t>(end - begin));
        }

        // _atoi (MSVC6): blanks, one optional sign, decimal digits; the 32 bit total wraps (total * 10 + digit - '0')
        int msvc6Atoi(const char *s)
        {
            while (isBlank(*s))
                ++s;
            const char sign = *s++;
            unsigned c = static_cast<unsigned char>(sign);
            if (sign == '-' || sign == '+')
                c = static_cast<unsigned char>(*s++);
            uint32_t total = 0;
            while (c >= '0' && c <= '9')
            {
                total = c + total * 10u - '0';
                c = static_cast<unsigned char>(*s++);
            }
            return static_cast<int>(sign == '-' ? 0u - total : total);
        }

        // _stricmp for ASCII
        bool equalsNoCase(const char *a, const char *b)
        {
            for (;; ++a, ++b)
            {
                char x = *a, y = *b;
                if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + 32);
                if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + 32);
                if (x != y)
                    return false;
                if (x == '\0')
                    return true;
            }
        }
    }

    namespace
    {
        void removeGlobal() { BoundConfigFile::global().remove(); }
    }

    // ---- Element --------------------------------------------------------------------------------------------------------------

    int BoundConfigFile::Element::getAsInt() const
    {
        const char *p = value_.c_str();
        if (p[0] != '0' || p[1] != 'x')
            return msvc6Atoi(p);
        p += 2;
        uint32_t total = 0;
        for (;; ++p)
        {
            unsigned c = static_cast<unsigned char>(*p);
            if (c == 0)
                return static_cast<int>(total);
            if (c >= 'A' && c <= 'Z')   // tolower
                c += 32;
            if (c >= '0' && c <= '9')
                total = (total << 4) | (c - '0');
            else if (c >= 'a' && c <= 'f')
                total = (total << 4) | (c - 'a' + 10);
            else
                return static_cast<int>(total);
        }
    }

    bool BoundConfigFile::Element::getAsBool() const
    {
        const char *p = value_.c_str();
        if (equalsNoCase(p, "true"))
            return true;
        if (equalsNoCase(p, "false"))
            return false;
        if (equalsNoCase(p, "yes"))
            return true;
        if (equalsNoCase(p, "no"))
            return false;
        return getAsInt() != 0;
    }

    // atof(value) (returned in st0, narrowed by the caller).  The MSVC6 scanner accepts blanks, a sign, decimal digits with an optional
    // fraction and an optional exponent introduced by e, E, d or D; it does not read hexadecimal digits, "inf" or "nan" (the host strtod would).
    float BoundConfigFile::Element::getAsFloat() const
    {
        const char *p = value_.c_str();
        while (isBlank(*p))
            ++p;
        std::string text;
        if (*p == '-' || *p == '+')
            text += *p++;
        int digits = 0;
        while (*p >= '0' && *p <= '9') { text += *p++; ++digits; }
        if (*p == '.')
        {
            text += *p++;
            while (*p >= '0' && *p <= '9') { text += *p++; ++digits; }
        }
        if (digits == 0)
            return 0.0f;
        if (*p == 'e' || *p == 'E' || *p == 'd' || *p == 'D')
        {
            const char *q = p + 1;
            std::string exponent = "e";
            if (*q == '-' || *q == '+')
                exponent += *q++;
            if (*q >= '0' && *q <= '9')
            {
                while (*q >= '0' && *q <= '9')
                    exponent += *q++;
                text += exponent;
            }
        }
        return static_cast<float>(std::strtod(text.c_str(), nullptr));
    }

    // also reconstructed in clientGraphics/GraphicsOptionTags.cpp; repeated here so Element is complete: four characters, blank padded, big endian
    uint32_t BoundConfigFile::Element::getAsTag() const
    {
        uint32_t tag = 0;
        const int length = static_cast<int>(value_.size());
        for (int i = 0; i < 4; ++i)
        {
            const char c = i < length ? value_[static_cast<std::size_t>(i)] : ' ';
            tag = (tag << 8) | static_cast<uint32_t>(static_cast<int>(c));   // as in the original, a char >= 0x80 sign-extends
        }
        return tag;
    }

    // ---- Key ------------------------------------------------------------------------------------------------------------------

    // the name is copied, an empty value list is created and addElement(value) stores the first value
    BoundConfigFile::Key::Key(const char *name, const char *firstValue) : name_(name)
    {
        addElement(firstValue);
    }

    void BoundConfigFile::Key::addElement(const char *value)
    {
        values_.push_back(Element(value));
    }

    int BoundConfigFile::Key::getCount() const
    {
        return static_cast<int>(values_.size());
    }

    // the walk shared: `for (i = 0; node != end && i <= index; ++i) if (i == index) return ...`
    const BoundConfigFile::Element *BoundConfigFile::Key::at(int index) const
    {
        int i = 0;
        for (std::list<Element>::const_iterator it = values_.begin(); it != values_.end() && i <= index; ++it, ++i)
            if (i == index)
                return &*it;
        return nullptr;
    }

    int BoundConfigFile::Key::getAsInt(int index, int def) const
    {
        const Element *e = at(index);
        return e ? e->getAsInt() : def;
    }

    bool BoundConfigFile::Key::getAsBool(int index, bool def) const
    {
        const Element *e = at(index);
        return e ? e->getAsBool() : def;
    }

    float BoundConfigFile::Key::getAsFloat(int index, float def) const
    {
        const Element *e = at(index);
        return e ? e->getAsFloat() : def;
    }

    const char *BoundConfigFile::Key::getAsString(int index, const char *def) const
    {
        const Element *e = at(index);
        return e ? e->getAsString() : def;
    }

    uint32_t BoundConfigFile::Key::getAsTag(int index, uint32_t def) const
    {
        const Element *e = at(index);
        return e ? e->getAsTag() : def;
    }

    // ---- Section --------------------------------------------------------------------------------------------------------------

    const BoundConfigFile::Key *BoundConfigFile::Section::findKey(const char *key) const
    {
        std::map<std::string, std::unique_ptr<Key> >::const_iterator it = keys_.find(key);
        return it == keys_.end() ? nullptr : it->second.get();
    }

    BoundConfigFile::Key *BoundConfigFile::Section::findKey(const char *key)
    {
        std::map<std::string, std::unique_ptr<Key> >::iterator it = keys_.find(key);
        return it == keys_.end() ? nullptr : it->second.get();
    }

    // new Key(name, value); an existing entry of that name is replaced
    void BoundConfigFile::Section::addKey(const char *key, const char *value)
    {
        keys_[key].reset(new Key(key, value));
    }

    int BoundConfigFile::Section::getKeyInt(const char *key, int index, int def) const
    {
        const Key *k = findKey(key);
        return k ? k->getAsInt(index, def) : def;
    }

    bool BoundConfigFile::Section::getKeyBool(const char *key, int index, bool def) const
    {
        const Key *k = findKey(key);
        return k ? k->getAsBool(index, def) : def;
    }

    float BoundConfigFile::Section::getKeyFloat(const char *key, int index, float def) const
    {
        const Key *k = findKey(key);
        return k ? k->getAsFloat(index, def) : def;
    }

    const char *BoundConfigFile::Section::getKeyString(const char *key, int index, const char *def) const
    {
        const Key *k = findKey(key);
        return k ? k->getAsString(index, def) : def;
    }

    uint32_t BoundConfigFile::Section::getKeyTag(const char *key, int index, uint32_t def) const
    {
        const Key *k = findKey(key);
        return k ? k->getAsTag(index, def) : def;
    }

    // ---- ConfigFile -----------------------------------------------------------------------------------------------------------

    BoundConfigFile::BoundConfigFile() : current_(nullptr), installed_(false) {}
    BoundConfigFile::~BoundConfigFile() {}

    BoundConfigFile &BoundConfigFile::global()
    {
        static BoundConfigFile instance;
        return instance;
    }

    BoundConfigFile::WarningSink BoundConfigFile::setWarningSink(WarningSink sink)
    {
        WarningSink previous = s_warningSink;
        s_warningSink = sink;
        return previous;
    }

    void BoundConfigFile::install()
    {
        sections_.clear();
        current_ = nullptr;
        if (this == &global())
            ExitChain::add(&removeGlobal, "ConfigFile::remove", 0, false);
        installed_ = true;
    }

    void BoundConfigFile::remove()
    {
        sections_.clear();
        current_ = nullptr;
        installed_ = false;
    }

    const BoundConfigFile::Section *BoundConfigFile::getSection(const char *name) const
    {
        std::map<std::string, std::unique_ptr<Section> >::const_iterator it = sections_.find(name);
        return it == sections_.end() ? nullptr : it->second.get();
    }

    BoundConfigFile::Section *BoundConfigFile::getSection(const char *name)
    {
        std::map<std::string, std::unique_ptr<Section> >::iterator it = sections_.find(name);
        return it == sections_.end() ? nullptr : it->second.get();
    }

    // new Section(name); an existing section of that name is replaced
    BoundConfigFile::Section *BoundConfigFile::createSection(const char *name)
    {
        std::unique_ptr<Section> &slot = sections_[name];
        if (slot.get() == current_)
            current_ = nullptr;
        slot.reset(new Section(name));
        return slot.get();
    }

    void BoundConfigFile::removeSection(const char *name)
    {
        std::map<std::string, std::unique_ptr<Section> >::iterator it = sections_.find(name);
        if (it != sections_.end())
        {
            if (it->second.get() == current_)
                current_ = nullptr;
            sections_.erase(it);
        }
    }

    bool BoundConfigFile::loadFile(const char *path)
    {
        current_ = nullptr;
        HANDLE file = CreateFileA(path, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            char message[256] = "";
            FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0, message, sizeof(message), nullptr);
            warn(std::string("ConfigFile::loadFile: ") + path + ": " + message);
            return false;
        }
        const DWORD size = GetFileSize(file, nullptr);
        if (size != 0xFFFFFFFFu)
        {
            std::vector<char> buffer(static_cast<std::size_t>(size) + 2);
            buffer[size] = '\n';
            buffer[size + 1] = '\0';
            DWORD read = 0;
            const BOOL ok = ReadFile(file, buffer.data(), size, &read, nullptr);
            if (ok && read == size)
                loadBuffer(buffer.data(), static_cast<std::size_t>(size) + 2);
        }
        CloseHandle(file);
        return true;   // the original returns 1 whenever the file could be opened
    }

    bool BoundConfigFile::loadBuffer(const char *buffer, std::size_t size)
    {
        const char *p = buffer;
        const char *const end = buffer + size;
        if (p < end)
        {
            while (*p != '\0')
            {
                while (isBlank(*p))        // leading blanks (the loop stops at the terminating NUL)
                    ++p;
                const char *newline = std::strchr(p, '\n');
                if (!newline)
                    newline = end - 1;
                const std::size_t count = static_cast<std::size_t>(newline - p);
                const std::string line(p, count);
                processLine(line.c_str());
                p += count + 1;
                while (p < end && *p != '\0' && isBlank(*p))   // blank run after the newline
                    ++p;
                if (p >= end)
                    break;
            }
        }
        return true;
    }

    void BoundConfigFile::processLine(const char *line)
    {
        if (line[0] == '#' || line[0] == ';')
            return;
        static const char kInclude[] = ".include ";
        const char *found = std::strstr(line, kInclude);
        if (line == found)
        {
            const std::size_t n = sizeof(kInclude) - 1;
            if (line[n] == '"')
            {
                const char *name = line + n + 1;
                const char *close = std::strchr(name, '"');
                if (!close)
                    close = name + std::strlen(name);   // DEVIATION: the original takes the length from a null pointer here
                const std::string path = slice(name, close);
                Section *saved = current_;
                if (!loadFile(path.c_str()))
                    warn("ConfigFile::processLine: unable to load include file " + path);
                current_ = saved;
            }
            return;
        }
        if (line[0] == '[')
        {
            const char *name = line + 1;
            const char *close = std::strchr(name, ']');
            if (!close)
                close = name + std::strlen(name);   // DEVIATION: the original takes the length from a null pointer here
            const std::string sectionName = slice(name, close);
            Section *section = getSection(sectionName.c_str());
            if (!section)
                section = createSection(sectionName.c_str());
            current_ = section;
            return;
        }
        processKeyValues(line);
    }

    void BoundConfigFile::processKeyValues(const char *text)
    {
        const char *p = text;
        if (*p == '\0')
            return;
        while (isBlank(*p))
            ++p;
        const char *eq = std::strchr(p, '=');
        if (!eq)
            return;   // DEVIATION: the original reads the byte before a null pointer (access violation)
        const char *keyEnd = eq;
        while (keyEnd > p && isBlank(keyEnd[-1]))   // trailing blanks of the key (the original also looks at p[-1] when the key is empty)
            --keyEnd;
        const std::string key = slice(p, keyEnd);

        p = eq + 1;
        char c = *p;
        while (c != '\0')
        {
            while (isBlank(*p))
                ++p;
            c = *p;
            const char *q = p;
            std::string value;
            if (c == '"')
            {
                ++p;
                q = p;
                while (*q != '\0' && *q != '"' && *q != '\n')
                    ++q;
                value = slice(p, q);
                if (*q == '"')
                    ++q;
            }
            else
            {
                while (*q != '\0' && !isBlank(*q) && *q != '#' && *q != '\n' && *q != '&' && *q != ';')
                    ++q;
                value = slice(p, q);
            }
            if (current_)   // DEVIATION: the original dereferences a null section when no [section] precedes the key
            {
                if (Key *existing = current_->findKey(key.c_str()))
                    existing->addElement(value.c_str());
                else
                    current_->addKey(key.c_str(), value.c_str());
            }
            while (*q != '\0' && isBlank(*q))
                ++q;
            c = *q;
            if (c == '&')
            {
                processKeyValues(q + 1);
                return;
            }
            if (c == '\0' || c == ';' || c == '#')
                return;
            p = q;
        }
    }

    bool BoundConfigFile::loadFromCommandLine(const char *commandLine)
    {
        const char *p = commandLine;
        char c = *p;
        while (c != '\0')
        {
            while (isBlank(*p))
                ++p;
            c = *p;
            if (c == '\0')
                break;
            const char *scanEnd;
            if (c == '@')
            {
                const char *begin = p + 1;
                scanEnd = begin;
                while (*scanEnd != '\0' && !isBlank(*scanEnd))
                    ++scanEnd;
                loadFile(slice(begin, scanEnd).c_str());
            }
            else if (c == '-' && p[1] == 's' && p[2] == ' ')
            {
                const char *begin = p + 3;
                scanEnd = begin;
                while (*scanEnd != '\0' && !isBlank(*scanEnd))
                    ++scanEnd;
                const std::string name = slice(begin, scanEnd);
                Section *section = getSection(name.c_str());
                if (!section)
                    section = createSection(name.c_str());
                current_ = section;
            }
            else
            {
                const char *eq = std::strchr(p, '=');
                if (!eq)
                    return true;   // DEVIATION: the original continues with a null pointer
                const std::string key = slice(p, eq);
                const char *begin = eq + 1;
                const bool quoted = *begin == '"';
                if (quoted)
                    ++begin;
                scanEnd = begin;
                while (*scanEnd != '\0')
                {
                    if (quoted ? *scanEnd == '"' : isBlank(*scanEnd))
                        break;
                    ++scanEnd;
                }
                const std::string value = slice(begin, scanEnd);
                if (quoted && *scanEnd == '"')
                    ++scanEnd;
                if (current_)   // DEVIATION: null section in the original
                {
                    if (Key *existing = current_->findKey(key.c_str()))
                        existing->addElement(value.c_str());
                    else
                        current_->addKey(key.c_str(), value.c_str());
                }
            }
            p = scanEnd;
            c = *p;
        }
        return true;
    }

    int BoundConfigFile::countOf(const Section *section, const char *key) const
    {
        const Key *k = section->findKey(key);
        return k ? k->getCount() : 0;
    }

    int BoundConfigFile::getKeyInt(const char *section, const char *key, int index, int def) const
    {
        const Section *s = getSection(section);
        return s ? s->getKeyInt(key, index, def) : def;
    }

    bool BoundConfigFile::getKeyBool(const char *section, const char *key, int index, bool def) const
    {
        const Section *s = getSection(section);
        return s ? s->getKeyBool(key, index, def) : def;
    }

    float BoundConfigFile::getKeyFloat(const char *section, const char *key, int index, float def) const
    {
        const Section *s = getSection(section);
        return s ? s->getKeyFloat(key, index, def) : def;
    }

    const char *BoundConfigFile::getKeyString(const char *section, const char *key, int index, const char *def) const
    {
        const Section *s = getSection(section);
        return s ? s->getKeyString(key, index, def) : def;
    }

    uint32_t BoundConfigFile::getKeyTag(const char *section, const char *key, int index, uint32_t def) const
    {
        const Section *s = getSection(section);
        return s ? s->getKeyTag(key, index, def) : def;
    }

    // the last value of the key (index = count - 1)
    int BoundConfigFile::getKeyInt(const char *section, const char *key, int def) const
    {
        const Section *s = getSection(section);
        if (!s || !s->findKey(key))
            return def;
        return s->getKeyInt(key, countOf(s, key) - 1, def);
    }

    bool BoundConfigFile::getKeyBool(const char *section, const char *key, bool def) const
    {
        const Section *s = getSection(section);
        if (!s || !s->findKey(key))
            return def;
        return s->getKeyBool(key, countOf(s, key) - 1, def);
    }

    float BoundConfigFile::getKeyFloat(const char *section, const char *key, float def) const
    {
        const Section *s = getSection(section);
        if (!s || !s->findKey(key))
            return def;
        return s->getKeyFloat(key, countOf(s, key) - 1, def);
    }

    const char *BoundConfigFile::getKeyString(const char *section, const char *key, const char *def) const
    {
        const Section *s = getSection(section);
        if (!s || !s->findKey(key))
            return def;
        return s->getKeyString(key, countOf(s, key) - 1, def);
    }

    uint32_t BoundConfigFile::getKeyTag(const char *section, const char *key, uint32_t def) const
    {
        const Section *s = getSection(section);
        if (!s || !s->findKey(key))
            return def;
        return s->getKeyTag(key, countOf(s, key) - 1, def);
    }
}
