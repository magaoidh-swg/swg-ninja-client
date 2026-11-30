// OptionManager.h -- typed, file-backed option registry (bool / float / int / std::string / Unicode string).
#ifndef SWG_UTILITY_SERVICES_OPTIONMANAGER_H
#define SWG_UTILITY_SERVICES_OPTIONMANAGER_H

#include <string>
#include <vector>

class ConfigFile;
class Iff;
class IffWriter;

class OptionManager
{
public:
    enum OptionType { T_bool = 0, T_float = 1, T_int = 2, T_stdString = 3, T_unicodeString = 4 };

    OptionManager();
    ~OptionManager();

    static void setOptionManagersEnabled(bool enabled);
    static bool getOptionManagersEnabled();
    // Stands for the global ConfigFile + its installed flag.  nullptr = not installed.
    static void setConfigFile(const ConfigFile *config);
    static const ConfigFile *getConfigFile();

    void load(const char *fileName);
    void save(const char *fileName);

    void registerOption(bool &variable, const char *section, const char *name);
    void registerOption(float &variable, const char *section, const char *name);
    void registerOption(int &variable, const char *section, const char *name);
    void registerOption(std::string &variable, const char *section, const char *name);
    void registerOption(std::u16string &variable, const char *section, const char *name);

    float findFloat(const char *section, const char *name, float defaultValue) const;

    // diagnostics / tests
    size_t getNumberOfRegisteredOptions() const { return m_registered.size(); }
    size_t getNumberOfSavedOptions() const { return m_saved.size(); }

private:
    OptionManager(const OptionManager &);
    OptionManager &operator=(const OptionManager &);

    struct Option
    {
        std::string name;        // +0
        std::string section;     // +4
        void       *variable;    // +8
        OptionType  type;        // +0xc
    };

    struct SavedOption
    {
        std::string name;
        std::string section;
        OptionType  type;
        bool        boolValue;
        float       floatValue;
        int         intValue;
        std::string stringValue;
        std::u16string unicodeValue;
    };

    void load(Iff &iff);
    void loadVersion0002(Iff &iff);
    void save(IffWriter &iff) const;
    void clearSavedLists();
    void copyOptionListIntersection();

    bool           findBool(const char *section, const char *name, bool defaultValue) const;
    int            findInt(const char *section, const char *name, int defaultValue) const;
    std::string    findStdString(const char *section, const char *name, const std::string &defaultValue) const;
    std::u16string findUnicodeString(const char *section, const char *name, const std::u16string &defaultValue) const;
    const SavedOption *findSaved(OptionType type, const char *section, const char *name) const;

    std::vector<Option>      m_registered;
    std::vector<SavedOption> m_saved;
};

#endif
