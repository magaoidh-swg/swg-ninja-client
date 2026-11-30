// DebugFlags.cpp -- see DebugFlags.h.
#include "DebugFlags.h"

#include "ConfigFile.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace
{
    typedef std::vector<DebugFlags::Flag> FlagVector;

    FlagVector ms_flagsSortedByName;             // 0193bfa8 / 0193bfac
    FlagVector ms_flagsSortedByReportPriority;   // 0193bf98 / 0193bf9c
    const ConfigFile *ms_config = nullptr;       // stands for ConfigFile::isInstalled

    // section strcmp, then name strcmp (unsigned bytes)
    bool sortByNameLess(const DebugFlags::Flag &lhs, const DebugFlags::Flag &rhs)
    {
        const int s = std::strcmp(lhs.section, rhs.section);
        if (s < 0)
            return true;
        if (s > 0)
            return false;
        return std::strcmp(lhs.name, rhs.name) < 0;
    }

    // *(lhs + 0xc) < *(rhs + 0xc)
    bool sortByReportPriorityLess(const DebugFlags::Flag &lhs, const DebugFlags::Flag &rhs)
    {
        return lhs.reportPriority < rhs.reportPriority;
    }
}

void DebugFlags::config(bool &variable, const char *section, const char *name)
{
    if (section && name && ms_config)
        variable = ms_config->getKeyBool(section, name, 0, variable);
}

void DebugFlags::insert(const Flag &flag)
{
    ms_flagsSortedByName.insert(std::lower_bound(ms_flagsSortedByName.begin(), ms_flagsSortedByName.end(), flag, sortByNameLess), flag);
    if (flag.reportRoutine1 || flag.reportRoutine2)
        ms_flagsSortedByReportPriority.insert(
            std::lower_bound(ms_flagsSortedByReportPriority.begin(), ms_flagsSortedByReportPriority.end(), flag, sortByReportPriorityLess), flag);
}

void DebugFlags::registerFlag(bool &variable, const char *section, const char *name)
{
    config(variable, section, name);

    Flag f;
    f.variable = &variable;
    f.section = section;
    f.name = name;
    f.reportPriority = 0;
    f.reportRoutine1 = nullptr;
    f.reportRoutine2 = nullptr;
    f.context = nullptr;
    insert(f);
}

void DebugFlags::registerFlag(bool &variable, const char *section, const char *name, ReportRoutine1 reportRoutine, int reportPriority)
{
    config(variable, section, name);

    Flag f;
    f.variable = &variable;
    f.section = section;
    f.name = name;
    f.reportPriority = reportPriority;
    f.reportRoutine1 = reportRoutine;
    f.reportRoutine2 = nullptr;
    f.context = nullptr;
    insert(f);
}

void DebugFlags::registerFlag(bool &variable, const char *section, const char *name, ReportRoutine2 reportRoutine, void *context, int reportPriority)
{
    config(variable, section, name);

    Flag f;
    f.variable = &variable;
    f.section = section;
    f.name = name;
    f.reportPriority = reportPriority;
    f.reportRoutine1 = nullptr;
    f.reportRoutine2 = reportRoutine;
    f.context = context;
    insert(f);
}

void DebugFlags::unregisterFlag(bool &variable)
{
    for (FlagVector::iterator i = ms_flagsSortedByName.begin(); i != ms_flagsSortedByName.end(); ++i)
    {
        if (i->variable == &variable)
        {
            ms_flagsSortedByName.erase(i);
            break;
        }
    }
    for (FlagVector::iterator i = ms_flagsSortedByReportPriority.begin(); i != ms_flagsSortedByReportPriority.end(); ++i)
    {
        if (i->variable == &variable)
        {
            ms_flagsSortedByReportPriority.erase(i);
            break;
        }
    }
}

const DebugFlags::Flag *DebugFlags::getFlag(const char *section, const char *name)
{
    for (FlagVector::const_iterator i = ms_flagsSortedByName.begin(); i != ms_flagsSortedByName.end(); ++i)
        if (std::strcmp(i->section, section) == 0 && std::strcmp(i->name, name) == 0)
            return &*i;
    return nullptr;
}

bool *DebugFlags::findFlag(const char *section, const char *name)
{
    const Flag *flag = getFlag(section, name);
    return flag ? flag->variable : nullptr;
}

int DebugFlags::getNumberOfFlags() { return static_cast<int>(ms_flagsSortedByName.size()); }

// retail does not range check; out of range yields nullptr here
const char *DebugFlags::getFlagSection(int index)
{
    return (index >= 0 && index < getNumberOfFlags()) ? ms_flagsSortedByName[static_cast<size_t>(index)].section : nullptr;
}
const char *DebugFlags::getFlagName(int index)
{
    return (index >= 0 && index < getNumberOfFlags()) ? ms_flagsSortedByName[static_cast<size_t>(index)].name : nullptr;
}

void DebugFlags::setConfigFile(const ConfigFile *config) { ms_config = config; }
int  DebugFlags::getNumberOfReportRoutines() { return static_cast<int>(ms_flagsSortedByReportPriority.size()); }
const DebugFlags::Flag *DebugFlags::getFlagByName(int index)
{
    return (index >= 0 && index < getNumberOfFlags()) ? &ms_flagsSortedByName[static_cast<size_t>(index)] : nullptr;
}
const DebugFlags::Flag *DebugFlags::getFlagByPriority(int index)
{
    return (index >= 0 && index < getNumberOfReportRoutines()) ? &ms_flagsSortedByReportPriority[static_cast<size_t>(index)] : nullptr;
}
void DebugFlags::reset()
{
    ms_flagsSortedByName.clear();
    ms_flagsSortedByReportPriority.clear();
    ms_config = nullptr;
}
