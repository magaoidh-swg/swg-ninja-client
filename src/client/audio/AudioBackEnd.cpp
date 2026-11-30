// AudioBackEnd.cpp -- see AudioBackEnd.h.
#include "AudioBackEnd.h"

#include "ConfigFile.h"
#include "Miles.h"
#include "MilesReplacement.h"
#include "MilesTrace.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace
{
    AudioBackEnd::Kind s_bound = AudioBackEnd::BE_none;
    const MilesApi *s_trace = nullptr;

    std::string lower(std::string s)
    {
        for (size_t i = 0; i < s.size(); ++i) s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
        return s;
    }
}

const char *AudioBackEnd::nameOf(Kind kind)
{
    return kind == BE_miles ? "miles" : (kind == BE_replacement ? "replacement" : "none");
}

AudioBackEnd::Kind AudioBackEnd::configured(const ConfigFile &config, std::string *note)
{
    const std::string fallback = "replacement";
    const std::string value = lower(config.getKeyString("ClientAudio", "audioBackEnd", 0, fallback));
    Kind kind = value == "replacement" ? BE_replacement : (value == "miles" ? BE_miles : BE_none);
    if (kind == BE_none)
    {
        if (note) *note = "[ClientAudio] audioBackEnd=" + value + " is not a back end (miles | replacement): " + fallback + " is used";
        kind = fallback == "miles" ? BE_miles : BE_replacement;
    }
    if (kind == BE_miles)
    {
        if (note) *note = "[ClientAudio] audioBackEnd=miles: Mss32.dll is a 32-bit library and cannot load in this 64-bit process; the replacement is used";
        kind = BE_replacement;
    }
    return kind;
}

AudioBackEnd::Kind AudioBackEnd::bind(const ConfigFile &config, const std::string &milesPath, std::string *log)
{
    unbind();
    if (config.getKeyBool("ClientAudio", "disableMiles", 0, false))
    {
        if (log) *log = "ClientAudio: [ClientAudio] disableMiles is set: no audio back end bound";
        return BE_none;
    }
    std::string note;
    const Kind kind = configured(config, &note);
    std::string line;
    if (kind == BE_miles)
    {
        const char *missingExport = nullptr;
        if (Miles::loadLibrary(milesPath.c_str(), &missingExport))
        {
            s_bound = BE_miles;
            line = "ClientAudio: Miles bound from " + milesPath;
        }
        else
            line = "ClientAudio: Miles not available (" + milesPath + (missingExport ? std::string(", missing export ") + missingExport : std::string()) +
                   "): audio will be disabled";
    }
    else
    {
        const MilesApi *table = MilesReplacement::api();
        const char *trace = std::getenv(MilesTrace::environmentVariable());
        if (trace != nullptr && *trace != '\0')
        {
            s_trace = MilesTrace::begin(table, trace);
            if (s_trace)
                table = s_trace;
            else
                std::fprintf(stderr, "ClientAudio: %s=%s: the trace file cannot be created\n", MilesTrace::environmentVariable(), trace);
        }
        Miles::setApi(table);
        s_bound = BE_replacement;
        line = std::string("ClientAudio: ") + MilesReplacement::description() + " bound" + (s_trace ? " (traced)" : "");
    }
    if (!note.empty())
        line += "; " + note;
    if (log) *log = line;
    return s_bound;
}

AudioBackEnd::Kind AudioBackEnd::bound()
{
    return s_bound;
}

void AudioBackEnd::unbind()
{
    if (s_bound == BE_miles)
        Miles::unloadLibrary();
    else if (s_bound == BE_replacement)
    {
        Miles::setApi(nullptr);
        if (s_trace)
        {
            MilesTrace::end();
            s_trace = nullptr;
        }
    }
    s_bound = BE_none;
}
