// Reporting.h -- crash-dump upload, the hardware survey and the mail transport of SwgClientSetup (SWGEmu_Setup.exe 0.0.171.845).
//
// Crash dumps: the client leaves "SwgClient_<x>.exe-<...>.txt/.mdmp/.log" files in its directory. At every start (both modes) the tool
//   collects their base names (archive attribute set, no directories), mails each set to swgbetatestcrashes@soe.sony.com through the
//   statically linked Blat 1.9.4 (SMTP host mail.station.sony.com, port 2525) when SendCrashLogs is set, appends a summary to
//   minidump.log ("-- %Y-%m-%d %H:%M sent|not sent", then "<name>.txt <first Exception/FATAL line>" per dump), deletes the three files of
//   every dump and tells the user (string 1109).
// Hardware survey: with SendHardwareInformation set, the machine description plus the user options is mailed whenever its CRC differs from
//   HardwareInformationCrc (see sendHardwareInformation for the original's CRC ping-pong).
//
// Blat (a third-party library) and the SOE mail host are not part of the reconstruction: sendMail builds the
// original's Blat argument vector and logs it as UNIMPLEMENTED instead of talking SMTP. Everything around it (file handling, registry,
// minidump.log, deletion) is reconstructed.
#ifndef SWG_CLIENT_SETUP_REPORTING_H
#define SWG_CLIENT_SETUP_REPORTING_H

#include <cstdint>
#include <string>
#include <vector>

namespace Reporting
{
    // UI hooks of processCrashDumps (DialogProgress and AfxMessageBox in the original); all optional
    class CrashUi
    {
    public:
        virtual ~CrashUi() {}
        virtual void beginProgress(int count) = 0;               // DialogProgress: Create, SetRange(0, count), SetStep(1), SetPos(0)
        virtual void setProgressText(const std::wstring &text) = 0;
        virtual bool stepAndCheckCancel() = 0;                   // StepIt + message pump; true when Cancel was pressed
        virtual void endProgress() = 0;
        virtual void showCrashMessage(const std::wstring &text) = 0;   // AfxMessageBox(text, MB_ICONINFORMATION)
    };

    // Blat's argv for one mail (argv[0] is left unset by the original; here it is "blat")
    std::vector<std::string> buildMailArguments(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                                                const std::vector<std::string> &attachments);
    void sendMail(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                  const std::vector<std::string> &attachments);

    std::wstring getVersionField(const std::wstring &name);    // between the first and the last '-'
    int getMajorVersion(const std::wstring &name);
    int getMinorVersion(const std::wstring &name);
    bool shouldSendCrash(const std::wstring &name);           // the test: major > 99999 || (major == 0 && minor > 99999)
    std::wstring getCrashSubject(const std::wstring &name);
    std::wstring readCrashBody(const std::wstring &name);
    std::wstring readCrashSummary(const std::wstring &name);
    std::wstring getMinidumpAttachment(const std::wstring &name);   // "<name>.mdmp" when it can be opened
    std::wstring getLogAttachment(const std::wstring &name);  // "<name>.log" when it can be opened
    std::wstring formatTime(int64_t time, const wchar_t *format);
    void deleteFile(const char *path);
    std::vector<std::wstring> findCrashDumps();               // the CFileFind loop of (current directory)
    void processCrashDumps(CrashUi *ui, int64_t now);
    void sendHardwareInformation(const std::wstring &commandLine);

    const char *getMailAddress();   // "swgbetatestcrashes@soe.sony.com"
}

#endif
