// ToolBugReporting.h -- mails (or just logs and deletes) the automated crash dumps left by earlier runs.
#ifndef SWG_CLIENT_BUGREPORTING_TOOLBUGREPORTING_H
#define SWG_CLIENT_BUGREPORTING_TOOLBUGREPORTING_H

#include <string>
#include <vector>

class ToolBugReporting
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static std::vector<std::string> findMinidumps(const char *prefix);
    static std::string getMinidumpFileName(const std::string &name);
    static std::string getTextFileName(const std::string &name);
    static std::string getSubject(const std::string &name);
    static std::string getBody(const std::string &name, const char *extra);
    static std::string getSummary(const std::string &name);

    static std::vector<std::string> buildMailArguments(const std::string &subject, const std::string &body, const std::vector<std::string> &attachments);
    static void sendMail(const std::string &subject, const std::string &body, const std::vector<std::string> &attachments);

    static bool processMinidumps(const char *prefix, const char *extra);
    static void clearMinidumps(const char *prefix);
    static bool hasMinidumps(const char *prefix);

    // reconstruction seam: replaces time(0) for the log header
    static void setTimeForTesting(long long secondsSinceEpoch);
};

#endif
