// PlayerMusicManager.cpp -- see PlayerMusicManager.h for what is not reconstructed.
#include "PlayerMusicManager.h"

#include "Crc.h"
#include "CrcString.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "MusicExternals.h"

#include <map>
#include <set>
#include <vector>

namespace
{
    // 0x88 bytes in the binary (11 STLport strings and the instrument id)
    struct PerformanceDataTableRow
    {
        PerformanceDataTableRow() : m_instrumentId(0) {}
        std::string m_intro;                // +0x00
        std::string m_mainLoop;             // +0x0c
        std::string m_flourish[8];          // +0x18
        std::string m_outro;                // +0x78
        int m_instrumentId;                 // +0x84
    };

    typedef std::map<int, std::string> FlourishParticleSystemPaths;
    typedef std::map<int, std::string> MusicParticleSystemPaths;       // keyed by PlayerMusicManager::ParticleType

    bool s_installed;
    MusicParticleSystemPaths s_musicParticleSystemPaths;
    FlourishParticleSystemPaths s_flourishLowParticleSystemPaths;
    FlourishParticleSystemPaths s_flourishMediumParticleSystemPaths;
    FlourishParticleSystemPaths s_flourishHighParticleSystemPaths;
    std::vector<PerformanceDataTableRow> s_performanceDataTableRows;
    const int s_flourishCount = 8;

    // the "path" of the first row whose "name" equals `name` (empty when none)
    std::string getParticleSystemPath(const DataTable &dataTable, const std::string &name)
    {
        const int rowCount = dataTable.getNumRows();
        for (int index = 0; index < rowCount; ++index)
            if (dataTable.getStringValue("name", index) == name)
                return dataTable.getStringValue("path", index);
        return std::string();
    }

    void loadFlourishParticlePaths(FlourishParticleSystemPaths &paths, const char *fileName)
    {
        Iff iff;
        if (!IffSource::open(fileName, iff, true))
            return;
        DataTable dataTable;
        dataTable.load(iff);
        for (int row = 0; row < dataTable.getNumRows(); ++row)
        {
            const int index = dataTable.getIntValue("index", row);
            const std::string &path = dataTable.getStringValue("path", row);
            paths.insert(std::make_pair(index, path));
        }
    }

    const FlourishParticleSystemPaths *chooseFlourishPaths(int skillMod)
    {
        if (skillMod < 50 && !s_flourishLowParticleSystemPaths.empty())
            return &s_flourishLowParticleSystemPaths;
        if (skillMod < 100 && !s_flourishMediumParticleSystemPaths.empty())
            return &s_flourishMediumParticleSystemPaths;
        if (!s_flourishHighParticleSystemPaths.empty())
            return &s_flourishHighParticleSystemPaths;
        return nullptr;
    }

    bool songIndexValid(int songIndex)
    {
        return songIndex >= 0 && songIndex < static_cast<int>(s_performanceDataTableRows.size());
    }
}

void PlayerMusicManager::install()
{
    s_installed = true;

    // performance table: only the rows of type "music"
    {
        Iff iff;
        if (IffSource::open("datatables/performance/performance.iff", iff, true))
        {
            DataTable dataTable;
            dataTable.load(iff);
            const int rowCount = dataTable.getNumRows();
            const int musicHash = static_cast<int>(CrcString::rawCrc("music"));
            for (int index = 0; index < rowCount; ++index)
            {
                if (dataTable.getIntValue("type", index) != musicHash)
                    continue;
                PerformanceDataTableRow row;
                row.m_intro = dataTable.getStringValue("intro", index);
                row.m_mainLoop = dataTable.getStringValue("mainloop", index);
                row.m_outro = dataTable.getStringValue("outro", index);
                row.m_instrumentId = dataTable.getIntValue("instrumentAudioId", index);
                row.m_flourish[0] = dataTable.getStringValue("flourish1", index);
                row.m_flourish[1] = dataTable.getStringValue("flourish2", index);
                row.m_flourish[2] = dataTable.getStringValue("flourish3", index);
                row.m_flourish[3] = dataTable.getStringValue("flourish4", index);
                row.m_flourish[4] = dataTable.getStringValue("flourish5", index);
                row.m_flourish[5] = dataTable.getStringValue("flourish6", index);
                row.m_flourish[6] = dataTable.getStringValue("flourish7", index);
                row.m_flourish[7] = dataTable.getStringValue("flourish8", index);
                s_performanceDataTableRows.push_back(row);
            }
        }
    }

    // music particles
    {
        Iff iff;
        if (IffSource::open("datatables/player_music/music_particles.iff", iff, true))
        {
            DataTable dataTable;
            dataTable.load(iff);
            s_musicParticleSystemPaths.insert(std::make_pair(static_cast<int>(PT_musicLoopBoring), getParticleSystemPath(dataTable, "musicLoopBoring")));
            s_musicParticleSystemPaths.insert(std::make_pair(static_cast<int>(PT_musicLoopEntertaining), getParticleSystemPath(dataTable, "musicLoopEntertaining")));
            s_musicParticleSystemPaths.insert(std::make_pair(static_cast<int>(PT_musicPaused), getParticleSystemPath(dataTable, "musicPaused")));
            s_musicParticleSystemPaths.insert(std::make_pair(static_cast<int>(PT_musicNotListening), getParticleSystemPath(dataTable, "musicNotListening")));
        }
    }

    loadFlourishParticlePaths(s_flourishLowParticleSystemPaths, "datatables/player_music/flourish_low_particles.iff");
    loadFlourishParticlePaths(s_flourishMediumParticleSystemPaths, "datatables/player_music/flourish_medium_particles.iff");
    loadFlourishParticlePaths(s_flourishHighParticleSystemPaths, "datatables/player_music/flourish_high_particles.iff");

    // every sound template of the song table, once, in string order
    if (MusicExternals::getPreloadPlayerMusicManager())
    {
        std::set<std::string> names;
        for (size_t i = 0; i < s_performanceDataTableRows.size(); ++i)
        {
            const PerformanceDataTableRow &row = s_performanceDataTableRows[i];
            names.insert(row.m_intro);
            names.insert(row.m_mainLoop);
            names.insert(row.m_outro);
            for (int f = 0; f < 8; ++f)
                names.insert(row.m_flourish[f]);
        }
        for (std::set<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
            MusicExternals::audio().preloadSoundTemplate(it->c_str());
    }

    ExitChain::add(&PlayerMusicManager::remove, "PlayerMusicManager::remove");
}

// the musicians and the performance particle systems are torn down by the performance library's hook, see MusicExternals::setPerformanceRemoveHook
void PlayerMusicManager::remove()
{
    s_installed = false;
    MusicExternals::runPerformanceRemoveHook();
    s_performanceDataTableRows.clear();
    s_musicParticleSystemPaths.clear();
    s_flourishLowParticleSystemPaths.clear();
    s_flourishMediumParticleSystemPaths.clear();
    s_flourishHighParticleSystemPaths.clear();
}

bool PlayerMusicManager::isInstalled() { return s_installed; }

std::string PlayerMusicManager::getMusicParticleSystemPath(ParticleType particleType)
{
    MusicParticleSystemPaths::const_iterator i = s_musicParticleSystemPaths.find(static_cast<int>(particleType));
    return i != s_musicParticleSystemPaths.end() ? i->second : std::string();
}

// the path of the last entry whose index is below flourishCount (the first entry when there is none)
std::string PlayerMusicManager::getFlourishParticleSystemPath(int skillMod, int flourishCount)
{
    const FlourishParticleSystemPaths *paths = chooseFlourishPaths(skillMod);
    if (!paths)
        return std::string();
    FlourishParticleSystemPaths::const_iterator found = paths->begin();
    for (FlourishParticleSystemPaths::const_iterator i = paths->begin(); i != paths->end(); ++i)
    {
        if (flourishCount > i->first)
            found = i;
        else
            break;
    }
    return found->second;
}

std::string PlayerMusicManager::getIntroSoundPath(int songIndex)
{
    return songIndexValid(songIndex) ? s_performanceDataTableRows[static_cast<size_t>(songIndex)].m_intro : std::string();
}

std::string PlayerMusicManager::getMainLoopSoundPath(int songIndex)
{
    return songIndexValid(songIndex) ? s_performanceDataTableRows[static_cast<size_t>(songIndex)].m_mainLoop : std::string();
}

std::string PlayerMusicManager::getOutroSoundPath(int songIndex)
{
    return songIndexValid(songIndex) ? s_performanceDataTableRows[static_cast<size_t>(songIndex)].m_outro : std::string();
}

// flourishIndex is 1 based; the binary lets 0 through its range check and then reads the string in front of flourish1, i.e. the main loop path
std::string PlayerMusicManager::getFlourishSoundPath(int songIndex, int flourishIndex)
{
    if (!songIndexValid(songIndex) || flourishIndex < 0 || flourishIndex > getMaximumFlourishCount())
        return std::string();
    const PerformanceDataTableRow &row = s_performanceDataTableRows[static_cast<size_t>(songIndex)];
    return flourishIndex == 0 ? row.m_mainLoop : row.m_flourish[flourishIndex - 1];
}

int PlayerMusicManager::getMaximumFlourishCount() { return s_flourishCount; }

int PlayerMusicManager::getInstrumentId(int performanceType)
{
    const int index = performanceType - 1;
    return songIndexValid(index) ? s_performanceDataTableRows[static_cast<size_t>(index)].m_instrumentId : 0;
}

int PlayerMusicManager::getNumberOfSongs() { return static_cast<int>(s_performanceDataTableRows.size()); }


