// BugReportMailer.cpp -- see BugReportMailer.h.
#include "BugReportMailer.h"

#include "Report.h"

namespace
{
    class UnimplementedMailer : public BugReportMailer
    {
    public:
        virtual int send(int argc, char **)
        {
            Report::setFlags(2);
            Report::printf("BugReportMailer UNIMPLEMENTED: Blat 1.9.4 SMTP transport is not reconstructed; %d argument(s) not sent\n", argc);
            return 1;
        }
    };

    UnimplementedMailer ms_default;
    BugReportMailer *ms_mailer = &ms_default;
}

BugReportMailer *BugReportMailer::getMailer() { return ms_mailer; }

void BugReportMailer::setMailer(BugReportMailer *mailer) { ms_mailer = mailer ? mailer : &ms_default; }
