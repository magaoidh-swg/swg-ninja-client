// SetupSharedMath.h / ConfigSharedMath -- sharedMath module setup and configuration.
#ifndef SWG_SHARED_MATH_SETUPSHAREDMATH_H
#define SWG_SHARED_MATH_SETUPSHAREDMATH_H

class ConfigFile;

class ConfigSharedMath
{
public:
    static void install(const ConfigFile &config);
    static bool getReportRangeLoopWarnings();
private:
    static bool ms_reportRangeLoopWarnings;
};

class SetupSharedMath
{
public:
    static void install(const ConfigFile &config);
};

#endif
