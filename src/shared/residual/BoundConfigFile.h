// BoundConfigFile.h -- the original client's ConfigFile (sharedUtility ConfigFile), reproduced function by function.
// src/shared/config/ConfigFile.{h,cpp} is the parser written from the .cfg file format; this class follows the original implementation.
//
// Global state of the original (here: one BoundConfigFile instance for the process, see global()):
//   std::map<const char *, Section *, strcmp-less> *sections  Section *currentSection  bool installed
// Functions:
//   install  sections = new map; currentSection = 0; ExitChain::add("ConfigFile::remove", 0, 0); installed = true
//   remove  delete every Section, clear and delete the map, installed = false
//   isInstalled isEmpty (sections.size == 0)
//   loadFile  currentSection = 0; CreateFileA(GENERIC_READ, no share, OPEN_EXISTING); GetFileSize; buffer of size+2 with '\n' and '\0'
//                           appended; ReadFile; loadBuffer(buffer, size + 2) when the read returned the whole file; closes the handle; returns
//                           false (after Warning("ConfigFile::loadFile: %s: %s")) when the file cannot be opened.  The caller of an .include
//                           restores currentSection.
//   loadBuffer  splits the buffer into lines at '\n': skips leading whitespace, copies one line, processLine(line)
//   processLine  ignores lines starting with '#' or ';';  ".include \"file\"" (strstr(line, ".include ") == line and a '"' right
//                           after it) loads that file (relative to the CURRENT DIRECTORY, not to the including file) and restores
//                           currentSection afterwards, Warning("ConfigFile::processLine: unable to load include file ...") on failure;
//                           "[Section]" selects (creating) the section;  anything else is parsed by processKeyValues
//   processKeyValues  "key = value [value ...] [& key = value ...]": the key ends before the '=' (trailing blanks trimmed), a value
//                           is a "quoted string" (ends at the closing quote, '\n' or end of text) or a run of non-blank characters that stops at
//                           '#', ';', '&' or '\n'; every value of the line is APPENDED to the key; '&' starts another assignment; ';' / '#' / end
//                           of text end the line
//   loadFromCommandLine  tokens separated by blanks:  "@file" loads a file;  "-s section" selects (creating) a section; any other token
//                           is "key=value" or key="value with blanks" (one value)
//   getSection (exact, case sensitive) createSection removeSection
//   getKeyInt(section, key, index, default) getKeyBool getKeyFloat getKeyString getKeyTag
//   getKeyInt(section, key, default) getKeyBool getKeyFloat getKeyString getKeyTag
//                           (the three argument forms read the LAST value of a repeated key: index = valueCount - 1)
//   Section:  ctor, dtor, findKey, addKey, getKeyInt, getKeyBool, getKeyFloat, getKeyString, getKeyTag
//   Key:      ctor(name, firstValue), dtor, addElement, getCount, getAsInt(index, def), getAsBool, getAsFloat, getAsString, getAsTag
//   Element:  ctor, dtor, operator=, getAsInt, getAsBool, getAsFloat, getAsString
//             (getAsTag is also implemented in clientGraphics/GraphicsOptionTags.cpp)
// Deliberate deviations:
//   * the original's STLport map nodes and its small-block allocator are replaced by std::map / std::list (iteration order and lookup are the same:
//     byte-wise strcmp ordering);  the original leaks the replaced pointer when createSection / addKey meets an existing name, this class frees it;
//   * getAsFloat scans the number like the MSVC6 atof and converts it with the host strtod: values with very long mantissas can
//     differ from the original in the last bit;
//   * the original's float getters never narrow: Element::getAsFloat leaves the atof DOUBLE in st0 and Key / Section / ConfigFile
//     return it unchanged (only the default is loaded with `fld dword`), so a caller that computes with
//     the result before storing it to a float sees the double value; these getters return a float that is already rounded (a caller that only
//     stores the result gets the same bits);
//   * createSection / removeSection clear currentSection when they replace or delete the current section; the original keeps the pointer
//     (to the leaked section after createSection, to freed memory after removeSection);
//   * bytes >= 0x80 are never blanks here; the original's isspace((char)c) indexes in front of the CRT ctype table for them (see isBlank).
#ifndef SWG_RESIDUAL_BOUNDCONFIGFILE_H
#define SWG_RESIDUAL_BOUNDCONFIGFILE_H

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <string>

namespace residual
{
    class BoundConfigFile
    {
    public:
        // The destructor, the copy constructor (the original copies the value POINTER, the copies share one buffer) and operator= are the
        // implicit members of the std::string value here.
        class Element
        {
        public:
            explicit Element(const char *value) : value_(value ? value : "") {}
            int getAsInt() const;
            bool getAsBool() const;
            float getAsFloat() const;
            const char *getAsString() const { return value_.c_str(); }
            uint32_t getAsTag() const;
        private:
            std::string value_;
        };

        class Key
        {
        public:
            Key(const char *name, const char *firstValue);
            void addElement(const char *value);
            int getCount() const;
            int getAsInt(int index, int def) const;
            bool getAsBool(int index, bool def) const;
            float getAsFloat(int index, float def) const;
            const char *getAsString(int index, const char *def) const;
            uint32_t getAsTag(int index, uint32_t def) const;
            const std::string &name() const { return name_; }   // getName (the destructor, scalar deleting: implicit)
        private:
            const Element *at(int index) const;
            std::string name_;
            std::list<Element> values_;
        };

        class Section
        {
        public:
            explicit Section(const char *name) : name_(name ? name : "") {}
            const Key *findKey(const char *key) const;
            Key *findKey(const char *key);
            void addKey(const char *key, const char *value);
            int getKeyInt(const char *key, int index, int def) const;
            bool getKeyBool(const char *key, int index, bool def) const;
            float getKeyFloat(const char *key, int index, float def) const;
            const char *getKeyString(const char *key, int index, const char *def) const;
            uint32_t getKeyTag(const char *key, int index, uint32_t def) const;
            const std::string &name() const { return name_; }   // getName
            std::size_t keyCount() const { return keys_.size(); }
            template <class F> void forEachKey(F f) const { for (const auto &k : keys_) f(*k.second); }
        private:
            std::string name_;
            std::map<std::string, std::unique_ptr<Key> > keys_;
        };

        BoundConfigFile();
        ~BoundConfigFile();

        static BoundConfigFile &global();   // the process-wide instance

        void install();                     // the global's install also registers ExitChain "ConfigFile::remove"
        void remove();
        bool isInstalled() const { return installed_; }
        bool isEmpty() const { return sections_.empty(); }

        bool loadFile(const char *path);
        bool loadBuffer(const char *buffer, std::size_t size);   // the buffer needs the two trailing bytes loadFile appends
        bool loadFromCommandLine(const char *commandLine);
        void processLine(const char *line);
        void processKeyValues(const char *text);

        const Section *getSection(const char *name) const;
        Section *getSection(const char *name);
        Section *createSection(const char *name);
        void removeSection(const char *name);
        Section *currentSection() const { return current_; }

        int getKeyInt(const char *section, const char *key, int index, int def) const;
        bool getKeyBool(const char *section, const char *key, int index, bool def) const;
        float getKeyFloat(const char *section, const char *key, int index, float def) const;
        const char *getKeyString(const char *section, const char *key, int index, const char *def) const;
        uint32_t getKeyTag(const char *section, const char *key, int index, uint32_t def) const;
        int getKeyInt(const char *section, const char *key, int def) const;
        bool getKeyBool(const char *section, const char *key, bool def) const;
        float getKeyFloat(const char *section, const char *key, float def) const;
        const char *getKeyString(const char *section, const char *key, const char *def) const;
        uint32_t getKeyTag(const char *section, const char *key, uint32_t def) const;

        template <class F> void forEachSection(F f) const { for (const auto &s : sections_) f(*s.second); }

        // Warning("ConfigFile::loadFile: %s: %s") and Warning("ConfigFile::processLine: unable to load include file ...") go through this sink
        // (default: ignore); the original calls the debug Warning() routine.
        typedef void (*WarningSink)(const char *text);
        static WarningSink setWarningSink(WarningSink sink);

    private:
        BoundConfigFile(const BoundConfigFile &);
        BoundConfigFile &operator=(const BoundConfigFile &);

        int countOf(const Section *section, const char *key) const;

        std::map<std::string, std::unique_ptr<Section> > sections_;
        Section *current_;
        bool installed_;
    };
}

#endif
