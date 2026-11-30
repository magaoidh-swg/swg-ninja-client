// CuiSoundManager.h -- UI sound names -> sound files (datatables/player/sounds.iff) and the UI sound canvas the UI library plays through.
#ifndef SWG_CLIENT_USERINTERFACE_CUISOUNDMANAGER_H
#define SWG_CLIENT_USERINTERFACE_CUISOUNDMANAGER_H

#include <map>
#include <string>

namespace CuiSoundManager
{
    void play(const std::string &name);                       // plays the sound registered under `name`; WARNING when there is none
    void restart(const std::string &name);                    // restarts it (Audio::restartSound)
    const std::string &findSoundPath(const std::string &name);   // "" when `name` is empty or unknown
    void install();                                           // also run by the first play / restart / findSoundPath
    bool isInstalled();
    void remove();                                            // test support: forgets the table so install runs again

    // The sound file table name and the warning texts are fixed strings of the executable
    extern const char *const SoundTableName;                  // "datatables/player/sounds.iff"
}

#endif
