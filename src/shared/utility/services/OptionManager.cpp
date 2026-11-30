// OptionManager.cpp -- see OptionManager.h.
#include "OptionManager.h"
#include "ConfigFile.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <cstring>
#include <exception>

namespace
{
    const Tag TAG_OPTN = TAG_STR("OPTN");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_BOOL = TAG_STR("BOOL");
    const Tag TAG_FLT  = TAG_STR("FLT ");
    const Tag TAG_INT  = TAG_STR("INT ");
    const Tag TAG_STDS = TAG_STR("STDS");
    const Tag TAG_UNIS = TAG_STR("UNIS");

    bool                s_optionManagersEnabled = true;
    const ConfigFile   *s_config = 0;                     // flag + the global ConfigFile

    // the unrolled byte compare of the original is a plain strcmp()==0; a null on either side never matches
    bool same(const char *a, const std::string &b)
    {
        return a != 0 && b == a;
    }
}

void OptionManager::setOptionManagersEnabled(bool enabled) { s_optionManagersEnabled = enabled; }
bool OptionManager::getOptionManagersEnabled() { return s_optionManagersEnabled; }
void OptionManager::setConfigFile(const ConfigFile *config) { s_config = config; }
const ConfigFile *OptionManager::getConfigFile() { return s_config; }

OptionManager::OptionManager()
{
}

// clearSavedLists, then the eight owned vectors go away
OptionManager::~OptionManager()
{
    clearSavedLists();
}

void OptionManager::clearSavedLists()
{
    m_saved.clear();
}

// ---------------------------------------------------------------------------------------------------------------------
// find helpers
const OptionManager::SavedOption *OptionManager::findSaved(OptionType type, const char *section, const char *name) const
{
    // & friends: first saved option with the same type, section (entry+4) and name (entry+0)
    for (size_t i = 0; i < m_saved.size(); ++i)
    {
        const SavedOption &o = m_saved[i];
        if (o.type == type && same(section, o.section) && same(name, o.name))
            return &o;
    }
    return 0;
}

bool OptionManager::findBool(const char *section, const char *name, bool defaultValue) const
{
    if (const SavedOption *o = findSaved(T_bool, section, name))
        defaultValue = o->boolValue;
    if (section != 0 && name != 0 && s_config != 0)
        return s_config->getKeyBool(section, name, 0, defaultValue);
    return defaultValue;
}

float OptionManager::findFloat(const char *section, const char *name, float defaultValue) const
{
    if (const SavedOption *o = findSaved(T_float, section, name))
        defaultValue = o->floatValue;
    if (section != 0 && name != 0 && s_config != 0)
        return s_config->getKeyFloat(section, name, 0, defaultValue);
    return defaultValue;
}

int OptionManager::findInt(const char *section, const char *name, int defaultValue) const
{
    if (const SavedOption *o = findSaved(T_int, section, name))
        defaultValue = o->intValue;
    if (section != 0 && name != 0 && s_config != 0)
        return s_config->getKeyInt(section, name, 0, defaultValue);
    return defaultValue;
}

std::string OptionManager::findStdString(const char *section, const char *name, const std::string &defaultValue) const
{
    std::string value = defaultValue;
    if (const SavedOption *o = findSaved(T_stdString, section, name))
        value = o->stringValue;
    if (section != 0 && name != 0 && s_config != 0)
        return s_config->getKeyString(section, name, 0, value);
    return value;
}

// no ConfigFile lookup for Unicode strings
std::u16string OptionManager::findUnicodeString(const char *section, const char *name, const std::u16string &defaultValue) const
{
    if (const SavedOption *o = findSaved(T_unicodeString, section, name))
        return o->unicodeValue;
    return defaultValue;
}

// ---------------------------------------------------------------------------------------------------------------------
// registration: append the record, then initialise the variable from find*()
void OptionManager::registerOption(bool &variable, const char *section, const char *name)
{
    Option option;
    option.name = name ? name : "";
    option.section = section ? section : "";
    option.variable = &variable;
    option.type = T_bool;
    m_registered.push_back(option);
    variable = findBool(section, name, variable);
}

void OptionManager::registerOption(float &variable, const char *section, const char *name)
{
    Option option;
    option.name = name ? name : "";
    option.section = section ? section : "";
    option.variable = &variable;
    option.type = T_float;
    m_registered.push_back(option);
    variable = findFloat(section, name, variable);
}

void OptionManager::registerOption(int &variable, const char *section, const char *name)
{
    Option option;
    option.name = name ? name : "";
    option.section = section ? section : "";
    option.variable = &variable;
    option.type = T_int;
    m_registered.push_back(option);
    variable = findInt(section, name, variable);
}

void OptionManager::registerOption(std::string &variable, const char *section, const char *name)
{
    Option option;
    option.name = name ? name : "";
    option.section = section ? section : "";
    option.variable = &variable;
    option.type = T_stdString;
    m_registered.push_back(option);
    variable = findStdString(section, name, variable);
}

void OptionManager::registerOption(std::u16string &variable, const char *section, const char *name)
{
    Option option;
    option.name = name ? name : "";
    option.section = section ? section : "";
    option.variable = &variable;
    option.type = T_unicodeString;
    m_registered.push_back(option);
    variable = findUnicodeString(section, name, variable);
}

// ---------------------------------------------------------------------------------------------------------------------
void OptionManager::load(const char *fileName)
{
    if (!s_optionManagersEnabled)
        return;

    // TreeFile::exists(file) && file is a structurally valid IFF, then Iff::open(file, optional)
    if (IffSource::exists(fileName))
    {
        Iff iff;
        if (IffSource::open(fileName, iff, true))
        {
            try
            {
                load(iff);
            }
            catch (const std::exception &)
            {
                // corrupt structure: the original's up-front validation rejects such a file silently
            }
        }
    }
    // (the retail build then walks the registered list when ConfigSharedUtility::getLogOptionManager() is set, calling
    //  Option::debugDump per entry; that function is a bare `ret` in the retail build -- nothing observable remains)
}

void OptionManager::load(Iff &iff)
{
    const bool entered = iff.enterForm(TAG_OPTN);     // the original ignores this result

    Tag version = 0;
    if (!iff.atEndOfForm())
        version = iff.getCurrentName();

    if (version > 0x3030302fu)                        // '0000' - 1
    {
        if (version < TAG_0002)
        {
            UtilityDiag::warning("OptionManager::load: detected old version (not 0002), skipping load...");
        }
        else if (version == TAG_0002)
        {
            loadVersion0002(iff);
        }
        else
        {
            // unknown newer version: the original only formats the location (DEBUG_FATAL compiled out)
        }
    }
    else
    {
        // unknown version below '0000': same -- nothing happens
    }

    if (entered)
        iff.exitForm();
}

void OptionManager::loadVersion0002(Iff &iff)
{
    std::vector<SavedOption> parsed;

    iff.enterForm(TAG_0002);
    while (iff.getNumberOfBlocksLeft() != 0)
    {
        if (iff.isCurrentForm())
        {
            // not produced by any writer; skip it (the original's enterChunk(0)/exitChunk pair would desynchronise here)
            iff.enterForm();
            iff.exitForm();
            continue;
        }

        const Tag tag = iff.getCurrentName();
        SavedOption o;
        o.boolValue = false;
        o.floatValue = 0.0f;
        o.intValue = 0;
        o.type = T_bool;

        if (tag == TAG_BOOL || tag == TAG_FLT || tag == TAG_INT || tag == TAG_STDS || tag == TAG_UNIS)
        {
            iff.enterChunk(tag);
            if (tag == TAG_BOOL)
            {
                o.type = T_bool;
                o.boolValue = iff.read_uint8() != 0;
            }
            else if (tag == TAG_FLT)
            {
                o.type = T_float;
                o.floatValue = iff.read_float();
            }
            else if (tag == TAG_INT)
            {
                o.type = T_int;
                o.intValue = iff.read_int32();
            }
            else if (tag == TAG_STDS)
            {
                o.type = T_stdString;
                o.stringValue = IffRead::cString(iff);
            }
            else
            {
                o.type = T_unicodeString;
                o.unicodeValue = IffRead::unicodeString(iff);
            }
            o.section = IffRead::cString(iff);       // first string read -> section (entry +4)
            o.name = IffRead::cString(iff);          // second string read -> name (entry +0)
            iff.exitChunk();
            parsed.push_back(o);
        }
        else
        {
            // unknown chunk: enterChunk(any) / exitChunk
            iff.enterChunk();
            iff.exitChunk();
        }
    }
    iff.exitForm();

    clearSavedLists();
    m_saved.swap(parsed);
    copyOptionListIntersection();
}

// for every saved option, for every registered option: same name, section and type -> copy the value
void OptionManager::copyOptionListIntersection()
{
    for (size_t s = 0; s < m_saved.size(); ++s)
    {
        const SavedOption &saved = m_saved[s];
        for (size_t r = 0; r < m_registered.size(); ++r)
        {
            const Option &reg = m_registered[r];
            if (reg.name == saved.name && reg.section == saved.section && reg.type == saved.type)
            {
                switch (reg.type)
                {
                case T_bool:          *static_cast<bool *>(reg.variable) = saved.boolValue; break;
                case T_float:         *static_cast<float *>(reg.variable) = saved.floatValue; break;
                case T_int:           *static_cast<int *>(reg.variable) = saved.intValue; break;
                case T_stdString:     *static_cast<std::string *>(reg.variable) = saved.stringValue; break;
                case T_unicodeString: *static_cast<std::u16string *>(reg.variable) = saved.unicodeValue; break;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
void OptionManager::save(const char *fileName)
{
    if (!s_optionManagersEnabled)
        return;
    IffWriter iff;
    save(iff);
    iff.write(fileName, true);      // result ignored
}

void OptionManager::save(IffWriter &iff) const
{
    iff.insertForm(TAG_OPTN);
    iff.insertForm(TAG_0002);
    for (size_t i = 0; i < m_registered.size(); ++i)
    {
        const Option &o = m_registered[i];
        switch (o.type)
        {
        case T_bool:
            iff.insertChunk(TAG_BOOL);
            iff.insertChunkData(*static_cast<const bool *>(o.variable) != false);
            break;
        case T_float:
            iff.insertChunk(TAG_FLT);
            iff.insertChunkData(*static_cast<const float *>(o.variable));
            break;
        case T_int:
            iff.insertChunk(TAG_INT);
            iff.insertChunkData(static_cast<int32_t>(*static_cast<const int *>(o.variable)));
            break;
        case T_stdString:
            iff.insertChunk(TAG_STDS);
            iff.insertChunkString(static_cast<const std::string *>(o.variable)->c_str());
            break;
        case T_unicodeString:
            iff.insertChunk(TAG_UNIS);
            iff.insertChunkString(*static_cast<const std::u16string *>(o.variable));
            break;
        default:
            continue;
        }
        iff.insertChunkString(o.section.c_str());
        iff.insertChunkString(o.name.c_str());
        iff.exitChunk();
    }
    iff.exitForm();
    iff.exitForm();
}
