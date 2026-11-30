// SetupLog.h -- diagnostics of the SwgClientSetup reconstruction (not part of the original).
//
// SETUP_UNIMPLEMENTED marks the parts of the original that are deliberately not reconstructed
// the message goes to OutputDebugString and, when the process has a console or redirected stderr, to stderr.
#ifndef SWG_CLIENT_SETUP_SETUP_LOG_H
#define SWG_CLIENT_SETUP_SETUP_LOG_H

namespace SetupLog
{
    void message(const char *format, ...);
    void unimplemented(const char *what, const char *detail);

    // The original's checked std::vector / basic_string accessors end in _invalid_parameter_noinfo, which terminates the
    // process (Watson). The reconstruction logs and terminates with the same status code.
    [[noreturn]] void invalidParameter(const char *where);
}

#define SETUP_UNIMPLEMENTED(what, detail) SetupLog::unimplemented(what, detail)

#endif
