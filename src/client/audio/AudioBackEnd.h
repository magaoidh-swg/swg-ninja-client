// AudioBackEnd.h -- which MilesApi the client's audio runs on: the real Mss32.dll (x86) or the Miles replacement (src/client/audio/backend),
// chosen by [ClientAudio] audioBackEnd.
#ifndef SWG_CLIENT_AUDIO_AUDIOBACKEND_H
#define SWG_CLIENT_AUDIO_AUDIOBACKEND_H

#include <string>

class ConfigFile;

namespace AudioBackEnd
{
    enum Kind
    {
        BE_none = 0,
        BE_miles,
        BE_replacement
    };

    // the back end [ClientAudio] audioBackEnd selects on this architecture (`note` receives why, when the key was overridden)
    Kind configured(const ConfigFile &config, std::string *note);
    const char *nameOf(Kind kind);

    // Binds the table Audio::install will use (nothing when [ClientAudio] disableMiles is set).  `milesPath` is the Mss32.dll to load for
    // BE_miles.  Returns the back end bound (BE_none when binding failed: Audio::install then reports the missing table and the client runs
    // without sound); `log` receives one line for the client log.
    Kind bind(const ConfigFile &config, const std::string &milesPath, std::string *log);
    Kind bound();
    // undoes bind (the trace is completed; Mss32.dll is unloaded)
    void unbind();
}

#endif
