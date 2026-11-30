// ConfigFile.cpp -- see ConfigFile.h.
#include "ConfigFile.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>

static std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string ConfigFile::toLower(const std::string &s)
{
    std::string r(s);
    for (size_t i = 0; i < r.size(); ++i) if (r[i] >= 'A' && r[i] <= 'Z') r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

static std::string dirOf(const std::string &p)
{
    size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? std::string(".") : p.substr(0, i);
}

static bool slurp(const std::string &path, std::string &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[4096]; size_t n;
    out.clear();
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return true;
}

bool ConfigFile::load(const std::string &path)
{
    std::string text;
    if (!slurp(path, text)) return false;
    size_t i = path.find_last_of("/\\");
    parseText(text, dirOf(path), i == std::string::npos ? path : path.substr(i + 1), 0);
    return true;
}

bool ConfigFile::loadClientConfig(const std::string &clientDir, const std::string &name)
{
    std::string dir = clientDir.empty() ? std::string(".") : clientDir;
    if (!load(dir + "/" + name)) return false;
    overrideLoaded_ = load(dir + "/misc/override.cfg");   // optional probe, silently ignored when absent
    return true;
}

std::vector<ConfigFile::SearchTree> ConfigFile::searchTrees() const
{
    std::vector<SearchTree> r;
    for (size_t i = 0; i < entries_.size(); ++i)
    {
        const Entry &e = entries_[i];
        if (toLower(e.section) != "sharedfile" || e.key.compare(0, 11, "searchTree_") != 0) continue;
        int sku = 0, pri = 0;
        if (sscanf(e.key.c_str() + 11, "%d_%d", &sku, &pri) != 2) continue;
        SearchTree t; t.sku = sku; t.priority = pri; t.file = e.value;
        r.push_back(t);
    }
    std::stable_sort(r.begin(), r.end(), [](const SearchTree &a, const SearchTree &b) {
        if (a.sku != b.sku) return a.sku < b.sku;
        return a.priority < b.priority;
    });
    return r;
}

bool ConfigFile::loadString(const std::string &text, const std::string &baseDir, const std::string &name)
{
    parseText(text, baseDir, name, 0);
    return true;
}

void ConfigFile::parseText(const std::string &text, const std::string &baseDir, const std::string &name, int depth)
{
    if (depth > 16) return;
    std::string section;
    size_t pos = 0; int lineNo = 0;
    while (pos <= text.size())
    {
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos) eol = text.size();
        std::string line = trim(text.substr(pos, eol - pos));
        pos = eol + 1; ++lineNo;
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.compare(0, 8, ".include") == 0)
        {
            std::string f = trim(line.substr(8));
            if (f.size() >= 2 && f[0] == '"' && f[f.size() - 1] == '"') f = f.substr(1, f.size() - 2);
            std::string full = baseDir + "/" + f, sub;
            if (slurp(full, sub)) parseText(sub, dirOf(full), f, depth + 1);
            else missing_.push_back(full);
            continue;
        }
        if (line[0] == '[')
        {
            size_t e = line.find(']');
            section = trim(line.substr(1, e == std::string::npos ? std::string::npos : e - 1));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        Entry e;
        e.section = section; e.key = trim(line.substr(0, eq));
        std::string v = trim(line.substr(eq + 1));
        if (v.size() >= 2 && v[0] == '"' && v[v.size() - 1] == '"') v = v.substr(1, v.size() - 2);
        e.value = v; e.sourceFile = name; e.line = lineNo;
        index_.insert(std::make_pair(toLower(e.section) + "\n" + toLower(e.key), entries_.size()));
        entries_.push_back(e);
    }
}

std::vector<std::string> ConfigFile::getValues(const std::string &section, const std::string &key) const
{
    std::vector<std::string> r;
    std::pair<std::multimap<std::string, size_t>::const_iterator, std::multimap<std::string, size_t>::const_iterator> range =
        index_.equal_range(toLower(section) + "\n" + toLower(key));
    std::vector<size_t> idx;
    for (std::multimap<std::string, size_t>::const_iterator it = range.first; it != range.second; ++it) idx.push_back(it->second);
    // multimap preserves insertion order for equal keys (C++11), so idx is already in definition order
    for (size_t i = 0; i < idx.size(); ++i) r.push_back(entries_[idx[i]].value);
    return r;
}

int ConfigFile::getKeyCount(const std::string &section, const std::string &key) const
{
    return (int)index_.count(toLower(section) + "\n" + toLower(key));
}

const ConfigFile::Entry *ConfigFile::lookup(const std::string &section, const std::string &key, int index) const
{
    std::vector<size_t> idx;
    std::pair<std::multimap<std::string, size_t>::const_iterator, std::multimap<std::string, size_t>::const_iterator> range =
        index_.equal_range(toLower(section) + "\n" + toLower(key));
    for (std::multimap<std::string, size_t>::const_iterator it = range.first; it != range.second; ++it) idx.push_back(it->second);
    if (index < 0 || (size_t)index >= idx.size()) return nullptr;
    return &entries_[idx[idx.size() - 1 - (size_t)index]];
}

std::string ConfigFile::getKeyString(const std::string &s, const std::string &k, int index, const std::string &def) const
{
    const Entry *e = lookup(s, k, index);
    return e ? e->value : def;
}

int ConfigFile::getKeyInt(const std::string &s, const std::string &k, int index, int def) const
{
    const Entry *e = lookup(s, k, index);
    return e ? (int)strtol(e->value.c_str(), nullptr, 0) : def;
}

float ConfigFile::getKeyFloat(const std::string &s, const std::string &k, int index, float def) const
{
    const Entry *e = lookup(s, k, index);
    return e ? (float)atof(e->value.c_str()) : def;
}

bool ConfigFile::getKeyBool(const std::string &s, const std::string &k, int index, bool def) const
{
    const Entry *e = lookup(s, k, index);
    if (!e) return def;
    std::string v = toLower(e->value);
    if (v == "true" || v == "yes" || v == "on") return true;
    if (v == "false" || v == "no" || v == "off") return false;
    return strtol(v.c_str(), nullptr, 0) != 0;   // "1"/"0" seen in options.cfg
}
