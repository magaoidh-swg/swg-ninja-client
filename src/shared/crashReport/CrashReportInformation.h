// CrashReportInformation.h -- the extra text lines appended to an automated crash dump report.
#ifndef SWG_CRASHREPORT_CRASHREPORTINFORMATION_H
#define SWG_CRASHREPORT_CRASHREPORTINFORMATION_H

#include <string>
#include <vector>

class CrashReportInformation
{
public:
    static void install();
    static void remove();                                                                           // the exit chain callback
    static void addStaticText(const char *format, ...);
    static void addDynamicText(const char *text);
    static void removeDynamicText(const char *text);
    static const char *get(int index);
    static void setLines(std::vector<std::string> const &first, std::vector<std::string> const &second);   // reconstruction seam
    static void clear();
};

#endif
