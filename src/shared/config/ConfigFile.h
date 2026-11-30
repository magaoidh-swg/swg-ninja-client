// ConfigFile.h -- SWG client .cfg parser.
#ifndef SWG_CONFIG_CONFIGFILE_H
#define SWG_CONFIG_CONFIGFILE_H

#include <map>
#include <string>
#include <vector>

class ConfigFile
{
public:
    struct Entry { std::string section, key, value, sourceFile; int line; };

    // Parse a file (recursively following .include). Returns false if the top-level file cannot be opened.
    // Missing included files are recorded in missingIncludes() and skipped.
    bool load(const std::string &path);
    bool loadString(const std::string &text, const std::string &baseDir, const std::string &sourceName = "<string>");

    // Client startup sequence: <clientDir>/<name> (with includes), then the optional <clientDir>/misc/override.cfg.
    // Returns false only if the main file cannot be opened.
    bool loadClientConfig(const std::string &clientDir, const std::string &name = "swgemu.cfg");
    bool overrideLoaded() const { return overrideLoaded_; }

    // [SharedFile] searchTree_<sku>_<priority>=<file> entries in MOUNT order: ascending sku, then ascending
    // priority, ties in config order (VERIFIED against the trace's 64 archive opens).
    struct SearchTree { int sku, priority; std::string file; };
    std::vector<SearchTree> searchTrees() const;

    const std::vector<Entry> &entries() const { return entries_; }          // include-expanded, in encounter order
    const std::vector<std::string> &missingIncludes() const { return missing_; }

    int  getKeyCount(const std::string &section, const std::string &key) const;
    // index 0 == most recently defined value (HYPOTHESIS), 1 == the one before, ...
    bool        getKeyBool(const std::string &section, const std::string &key, int index, bool def) const;
    int         getKeyInt(const std::string &section, const std::string &key, int index, int def) const;
    float       getKeyFloat(const std::string &section, const std::string &key, int index, float def) const;
    std::string getKeyString(const std::string &section, const std::string &key, int index, const std::string &def) const;
    // All values in definition order.
    std::vector<std::string> getValues(const std::string &section, const std::string &key) const;

    static std::string toLower(const std::string &s);
private:
    void parseText(const std::string &text, const std::string &baseDir, const std::string &name, int depth);
    const Entry *lookup(const std::string &section, const std::string &key, int index) const;
    std::vector<Entry> entries_;
    std::vector<std::string> missing_;
    bool overrideLoaded_ = false;
    std::multimap<std::string, size_t> index_;   // lower(section)+'\n'+lower(key) -> entry index
};

#endif
