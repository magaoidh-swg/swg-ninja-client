// BugReportMailer.h -- the seam over the embedded Blat 1.9.4 SMTP mailer.
#ifndef SWG_CLIENT_BUGREPORTING_BUGREPORTMAILER_H
#define SWG_CLIENT_BUGREPORTING_BUGREPORTMAILER_H

class BugReportMailer
{
public:
    virtual ~BugReportMailer() {}
    virtual int send(int argc, char **argv) = 0;      // Blat main

    // the process-wide mailer (never null); setMailer(0) restores the logging default
    static BugReportMailer *getMailer();
    static void setMailer(BugReportMailer *mailer);
};

#endif
