// w14_04_ui_sound_test.cpp -- CuiSoundManager (play, restart, findSoundPath, install) over the REAL
// audio library (Audio / SoundTemplateList / Sound2d) with the recording Miles shim of tests/audio (no audio hardware), and every seam that reaches it.
//   * synthetic table (an in-memory datatables/player/sounds.iff): the first row of a duplicated name wins (std::map::insert), an unknown or empty name finds "" and plays
//     nothing (a Warning), play() leaves exactly the Miles calls that Audio::playSound(path) leaves for the mapped path (compared call for call, the
//     handles and the float bit patterns included), restart() the ones of Audio::restartSound(path);
//   * the seams: CuiManagersHost::playNewMailSound ("incoming_mail"), the CuiRadialMenuManager host (negative / select), the ship hook of UiSoundHost (negative),
//     UIMenuContext::PlaySound / UIManager::PlaySound through CuiLayer::SoundCanvas (-> Audio::playSound) and PlaySoundGenericNegative (-> "negative").
#include "AudioTestEnv.h"

#include "AudioBindings.h"
#include "AudioServices.h"
#include "AudioTypes.h"
#include "CuiManagersHost.h"
#include "CuiRadialMenuManager.h"
#include "CuiSoundCanvas.h"
#include "CuiSoundManager.h"
#include "CuiSounds.h"
#include "DataTableManager.h"
#include "IffSource.h"
#include "ConfigClientAudio.h"
#include "ScreenHostsInternal.h"
#include "ShipObjectExternals.h"
#include "Sound2.h"
#include "Sound2d.h"
#include "Sound2dTemplate.h"
#include "Sound3d.h"
#include "SoundTemplateList.h"
#include "UIManager.h"
#include "UIMenuContext.h"

#include <map>
#include <memory>
#include <set>

using namespace AudioTest;

namespace
{
    // ---- in-memory IFF files + the installed client behind one provider ------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    // DTII / 0001 with two string columns
    std::string stringTable(const std::vector<std::pair<std::string, std::string> > &rows)
    {
        std::string cols;
        le32(cols, 2);
        cols += std::string("name") + '\0' + std::string("file") + '\0';
        std::string types;
        types += std::string("s") + '\0' + std::string("s") + '\0';
        std::string body;
        le32(body, static_cast<uint32_t>(rows.size()));
        for (size_t i = 0; i < rows.size(); ++i)
            body += rows[i].first + '\0' + rows[i].second + '\0';
        return form("DTII", form("0001", chunk("COLS", cols) + chunk("TYPE", types) + chunk("ROWS", body)));
    }

    class CompositeProvider : public IffProvider
    {
    public:
        CompositeProvider() : vfs(nullptr) {}
        std::map<std::string, std::string> memory;
        const TreeFile *vfs;
        virtual bool exists(const std::string &p) const { return memory.count(p) != 0 || (vfs && vfs->exists(p)); }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            if (std::getenv("AUDIO_TEST_VERBOSE")) std::printf("[iff read %s]\n", p.c_str());
            std::map<std::string, std::string>::const_iterator i = memory.find(p);
            if (i != memory.end())
            {
                out.assign(i->second.begin(), i->second.end());
                return true;
            }
            return vfs && vfs->open(p, out);
        }
    };
    CompositeProvider g_provider;

    class MemoryFileSystem : public AudioFileSystem
    {
    public:
        std::unique_ptr<AudioFile> open(const char *path) override
        {
            const std::string name(path);       // only the sample files exist (the audio start up also probes data tables, which must not be found)
            if (name.size() < 4 || name.compare(name.size() - 4, 4, ".wav") != 0)
                return std::unique_ptr<AudioFile>();
            return std::unique_ptr<AudioFile>(new AudioFile(std::vector<uint8_t>(64, 0x55)));
        }
    };

    // ---- audio bring up (the shim's fake Miles) -------------------------------------------------------------------------------------------------
    ConfigFile g_audioConfig;
    void startAudio(AudioFileSystem &fs)
    {
        g_audioConfig.loadString("[ClientAudio]\n\tdisableMiles=false\n\tenabled=true\n\tmaxSampleCount=32\n", ".");
        AudioOptions::setConfigFile(&g_audioConfig);
        AudioServices::setFileSystem(&fs);
        MilesShim::reset(MilesShim::Config());
        Miles::setApi(MilesShim::api());
        ConfigClientAudio::install();
        Sound2::install();
        Sound2d::install();
        Sound3d::install();
        SoundTemplateList::install();
        ACHECK(Audio::install(), "Audio::install");
    }
    void stopAudio()
    {
        Audio::remove();
        SoundTemplateList::remove();
        Sound2d::remove();
        Sound3d::remove();
        Miles::setApi(nullptr);
        AudioServices::setFileSystem(nullptr);
    }

    void addTemplate(const std::string &name)
    {
        Sound2dTemplate *const t = new Sound2dTemplate(name.c_str());
        t->addSample("sound/ui_sample.wav", false);
        t->setSoundCategory(Audio::SC_userInterface);
        t->setLoopCountMin(1);                           // a stored count of 0 plays once (Sound2dTemplate::apply increments it)
        t->setLoopCountMax(1);
        t->setVolumeMin(1.0f);
        t->setVolumeMax(1.0f);
        SoundTemplateList::fetchNew(t);
    }

    const char *const kTableNames[] = { "negative", "select", "incoming_mail", "backpack_open", "dup" };
    const char *const kTablePaths[] = { "sound/ui_negative.snd", "sound/ui_select.snd", "sound/ui_mail.snd", "sound/ui_backpack.snd", "sound/dup_first.snd" };

    std::string joined(const std::vector<std::string> &lines, size_t from)
    {
        std::string s;
        for (size_t i = from; i < lines.size(); ++i)
            s += lines[i] + "\n";
        return s;
    }

    // runs `action` on a fresh audio system (templates for every table path + the two files) and returns the Miles calls it made after the bring up
    template <class F>
    std::string measure(F action, bool installTable = true)
    {
        MemoryFileSystem fs;
        startAudio(fs);
        for (size_t i = 0; i < sizeof(kTablePaths) / sizeof(kTablePaths[0]); ++i)
            addTemplate(kTablePaths[i]);
        addTemplate("sound/dup_second.snd");
        CuiSoundManager::remove();
        if (installTable)
            CuiSoundManager::install();
        const size_t from = MilesShim::log().size();
        action();
        Audio::alter(0.1f, nullptr);                    // the queued sound is started by the next audio frame (the listener is not needed for 2d sounds)
        const std::string log = joined(MilesShim::log(), from);
        stopAudio();
        return log;
    }

    int countOf(const std::string &log, const char *needle);
    int starts(const std::string &log)
    {
        return countOf(log, "AIL_start_sample") + countOf(log, "AIL_start_3D_sample") + countOf(log, "AIL_start_stream");
    }

    int countOf(const std::string &log, const char *needle)
    {
        int n = 0;
        for (size_t at = log.find(needle); at != std::string::npos; at = log.find(needle, at + 1))
            ++n;
        return n;
    }

    // ---- the synthetic table ----------------------------------------------------------------------------------------------------------------------
    void testSyntheticTable()
    {
        std::printf("-- CuiSoundManager over an in-memory sounds table\n");
        std::vector<std::pair<std::string, std::string> > rows;
        for (size_t i = 0; i < sizeof(kTableNames) / sizeof(kTableNames[0]); ++i)
            rows.push_back(std::make_pair(kTableNames[i], kTablePaths[i]));
        rows.push_back(std::make_pair("dup", "sound/dup_second.snd"));          // a second row for "dup": std::map::insert keeps the first
        g_provider.memory["datatables/player/sounds.iff"] = stringTable(rows);

        // the lookups
        CuiSoundManager::remove();
        ACHECK(!CuiSoundManager::isInstalled(), "removed");
        ACHECK(CuiSoundManager::findSoundPath("negative") == "sound/ui_negative.snd", "findSoundPath installs lazily and finds the row");
        ACHECK(CuiSoundManager::isInstalled(), "installed by the first lookup");
        ACHECK(CuiSoundManager::findSoundPath("dup") == "sound/dup_first.snd", "the first row of a duplicated name wins");
        ACHECK(CuiSoundManager::findSoundPath("").empty(), "empty name");
        ACHECK(CuiSoundManager::findSoundPath("no_such_sound").empty(), "unknown name");

        // play(): the Miles calls equal those of Audio::playSound(mapped path)
        const std::string viaManager = measure([] { CuiSoundManager::play("negative"); });
        const std::string direct = measure([] { Audio::playSound("sound/ui_negative.snd", static_cast<const AudioCell *>(nullptr)); });
        ACHECK(!direct.empty(), "the direct play made Miles calls");
        ACHECK(starts(direct) == 1, "one sound started (%d)\n%s", starts(direct), direct.c_str());
        ACHECK(viaManager == direct, "play(\"negative\") == Audio::playSound(\"sound/ui_negative.snd\") call for call:\n--- manager\n%s--- direct\n%s", viaManager.c_str(), direct.c_str());

        // a name that maps to nothing plays nothing and warns with the text
        warnings().clear();
        const std::string unknown = measure([] { CuiSoundManager::play("no_such_sound"); });
        ACHECK(countOf(unknown, "AIL_start_sample") == 0 && countOf(unknown, "AIL_allocate_sample_handle") == 0, "unknown name starts no sample");
        bool warned = false;
        for (size_t i = 0; i < warnings().size(); ++i)
            if (warnings()[i].find("No path exists for sound name [no_such_sound]") != std::string::npos)
                warned = true;
        ACHECK(warned, "the warning");
        const std::string emptyName = measure([] { CuiSoundManager::play(""); });
        ACHECK(countOf(emptyName, "AIL_start_sample") == 0, "empty name starts no sample");

        // restart(): Audio::restartSound(path, nullptr, 0)
        const std::string restarted = measure([] { CuiSoundManager::restart("select"); });
        const std::string restartedDirect = measure([] { Audio::restartSound("sound/ui_select.snd", nullptr, 0.0f); });
        ACHECK(!restartedDirect.empty() && restarted == restartedDirect, "restart(\"select\") == Audio::restartSound(\"sound/ui_select.snd\")");

        // the duplicated name plays the first file
        const std::string dupManager = measure([] { CuiSoundManager::play("dup"); });
        const std::string dupDirect = measure([] { Audio::playSound("sound/dup_first.snd", static_cast<const AudioCell *>(nullptr)); });
        ACHECK(dupManager == dupDirect, "play(\"dup\") plays the first row's file");

        // ---- the seams ------------------------------------------------------------------------------------------------------------------------------
        const std::string mailDirect = measure([] { Audio::playSound("sound/ui_mail.snd", static_cast<const AudioCell *>(nullptr)); });
        const std::string mail = measure([] { CuiManagersHost::get().playNewMailSound(); });
        ACHECK(!mail.empty() && mail == mailDirect, "CuiManagersHost::playNewMailSound plays the incoming_mail sound");

        ScreenHostsInternal::installRadialMenuHost();
        const std::string negative = measure([] { CuiRadialMenuManager::host().playNegativeSound(); });
        ACHECK(negative == direct, "the radial menu host's negative sound is CuiSoundManager::play(negative)");
        const std::string selectDirect = measure([] { Audio::playSound("sound/ui_select.snd", static_cast<const AudioCell *>(nullptr)); });
        const std::string select = measure([] { CuiRadialMenuManager::host().playActionSound(); });
        ACHECK(!select.empty() && select == selectDirect, "the radial menu host's action sound is CuiSoundManager::play(select)");
        ScreenHostsInternal::removeRadialMenuHost();

        void (*const negativeBefore)() = ShipObjectExternals::hooks().playNegativeUiSound;
        ScreenHostsInternal::installUiSoundHost();
        ACHECK(ScreenHostsInternal::isUiSoundHostInstalled(), "UiSoundHost installed");
        const std::string shipNegative = measure([] { ShipObjectExternals::hooks().playNegativeUiSound(); });   // ship weapons that cannot fire
        ACHECK(shipNegative == direct, "the ship negative sound is CuiSoundManager::play(negative)");
        // the ship's Audio::playSound hook has one owner, AudioBindings::install (SetupClientGame)
        AudioBindings::install();
        const std::string shipAlarmDirect = measure([] { Audio::playSound("sound/ui_mail.snd"); });
        const std::string shipAlarm = measure([] { ShipObjectExternals::hooks().playSound("sound/ui_mail.snd"); });
        ACHECK(!shipAlarm.empty() && shipAlarm == shipAlarmDirect, "the ship playSound hook is Audio::playSound(path)");
        ScreenHostsInternal::removeUiSoundHost();
        ACHECK(ShipObjectExternals::hooks().playNegativeUiSound == negativeBefore, "removeUiSoundHost puts the previous negative sound hook back");

        // UIManager::PlaySound -> CuiLayer::SoundCanvas::Play (the path is built: "sound/" in front, ".snd" behind) -> Audio::playSound
        const std::string menuDirect = measure([] { Audio::playSound("sound/ui_select.snd", static_cast<const AudioCell *>(nullptr)); });
        CuiLayer::SoundCanvas canvas;
        UIManager::gUIManager().SetSoundCanvas(&canvas);
        const std::string menu = measure([] { UIMenuContext::PlaySound("ui_select"); });
        ACHECK(!menu.empty() && menu == menuDirect, "UIMenuContext::PlaySound reaches the sound canvas (%d starts)", countOf(menu, "AIL_start_sample"));
        // CuiSoundManager::play("negative")
        const std::string canvasNegative = measure([] { UIManager::gUIManager().PlaySoundGenericNegative(); });
        ACHECK(canvasNegative == direct, "PlaySoundGenericNegative plays the negative UI sound");
        UIManager::gUIManager().SetSoundCanvas(nullptr);
        const std::string noCanvas = measure([] { UIMenuContext::PlaySound("ui_select"); });
        const std::string idle = measure([] {});
        ACHECK(noCanvas == idle, "without a sound canvas UIManager::PlaySound does nothing");
        CuiSoundManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    initFoundation();
    IffSource::setProvider(&g_provider);

    testSyntheticTable();

    std::printf("%d checks, %d failed\n", checks(), failures());
    return failures() ? 1 : 0;
}
