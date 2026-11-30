// ClientBugReporting.h -- configuration and mail submission of the client's bug reporting.
#ifndef SWG_CLIENT_BUGREPORTING_CLIENTBUGREPORTING_H
#define SWG_CLIENT_BUGREPORTING_CLIENTBUGREPORTING_H

#include <string>
#include <vector>

class ConfigFile;

class ClientBugReporting
{
public:
    static void loadConfiguration(const ConfigFile *config);
    static void install();
    static void remove();
    static bool isInstalled();

    static bool getDisableToolBugReports();
    static const char *getEmailAddress();
    static const char *getFromEmailAddress();
    static const char *getSmtpServer();
    static const char *getSmtpPort();
    static const char *getCrashReporterExeName();

    // file names (not paths) matching `pattern` whose attributes include all of `requiredAttributes`'s bits (any, as the original tests
    // (mask & attributes) != 0) and none of `excludedAttributes`; names starting with '.' are skipped
    static std::vector<std::string> findFiles(const char *pattern, unsigned requiredAttributes, unsigned excludedAttributes);

    // the Blat argument vector (argv[0] is left unset by the original; "" here)
    static std::vector<std::string> buildMailArguments(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                                                       const std::vector<std::string> &attachments, bool attachLatestMinidump);
    static bool sendMail(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                         const std::vector<std::string> &attachments, bool attachLatestMinidump);

    static void setMinidumpProcessId(int id);                               // written by nothing in the retail code
};

#endif
