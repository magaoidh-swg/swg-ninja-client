// audio_unit_test -- clientAudio pieces checked over the recording Miles shim (MilesShim.h).
//
//  1. SAMPLE INFORMATION: field mapping from AILSOUNDINFO, the empty result when the file is missing or Miles is off.
//  2. The two unreferenced Sound2 globals.
#include "AudioTestEnv.h"

#include <windows.h>

#include "ConfigClientAudio.h"
#include "Sound2.h"
#include "Sound2d.h"
#include "Sound3d.h"
#include "SoundTemplateList.h"

#include <fstream>
#include <map>
#include <set>

using namespace AudioTest;

namespace
{
    // ------------------------------------------------------------------------------------------------ in-memory file system
    class MemoryFileSystem : public AudioFileSystem
    {
    public:
        std::map<std::string, std::vector<uint8_t>> files;
        std::unique_ptr<AudioFile> open(const char *path) override
        {
            std::map<std::string, std::vector<uint8_t>>::const_iterator it = files.find(path);
            if (it == files.end()) return std::unique_ptr<AudioFile>();
            return std::unique_ptr<AudioFile>(new AudioFile(it->second));
        }
    };

    void startAudio()
    {
        ConfigFile cfg;
        cfg.loadString("[ClientAudio]\n\tdisableMiles=false\n\tenabled=true\n\tmaxSampleCount=32\n", ".");
        AudioOptions::setConfigFile(&cfg);
        static ConfigFile s_cfg;                       // must outlive Audio::install's use of the options
        s_cfg.loadString("[ClientAudio]\n\tdisableMiles=false\n\tenabled=true\n\tmaxSampleCount=32\n", ".");
        AudioOptions::setConfigFile(&s_cfg);
        Miles::setApi(MilesShim::api());
        ConfigClientAudio::install();
        Sound2::install();
        Sound2d::install();
        Sound3d::install();
        SoundTemplateList::install();
    }

    // ------------------------------------------------------------------------------------------------ 1. sample information
    void testSampleInformation()
    {
        MemoryFileSystem fs;
        fs.files["sound/info_test.wav"] = std::vector<uint8_t>(64, 0x55);
        AudioServices::setFileSystem(&fs);

        // not installed: the original checks (Miles started) before touching the file
        Audio::SampleInformation off = Audio::getSampleInformation("sound/info_test.wav");
        ACHECK(off.sampleRate == 0 && off.dataLength == 0 && off.type.empty() && off.totalSeconds == 0.0f, "Miles off: all zero");

        MilesShim::Config config;
        config.fileTypeResult = 1;
        config.totalMs = 2500;
        MilesShim::reset(config);
        startAudio();
        ACHECK(Audio::install(), "Audio::install");

        const Audio::SampleInformation info = Audio::getSampleInformation("sound/info_test.wav");
        // MilesShim::f_WAV_info reports format 1, 22050 Hz, 16 bit, mono, 1000 samples, 2000 data bytes, block size 2
        ACHECK(info.format == 1 && info.sampleRate == 22050 && info.bitsPerSample == 16 && info.channels == 1, "AILSOUNDINFO mapping (%d %d %d %d)",
               info.format, info.sampleRate, info.bitsPerSample, info.channels);
        ACHECK(info.sampleCount == 1000 && info.dataLength == 2000 && info.blockSize == 2, "samples/data/block (%d %d %d)", info.sampleCount, info.dataLength, info.blockSize);
        ACHECK(info.totalSeconds == 2500 * 0.001f || info.totalSeconds == static_cast<float>(2500) * 0.001f, "total seconds %g", static_cast<double>(info.totalSeconds));
        ACHECK(info.type == "Standard PCM wav file", "type text '%s'", info.type.c_str());

        const Audio::SampleInformation none = Audio::getSampleInformation("sound/does_not_exist.wav");
        ACHECK(none.sampleRate == 0 && none.type.empty(), "missing file: empty result");
        const Audio::SampleInformation empty = Audio::getSampleInformation("");
        ACHECK(empty.sampleRate == 0 && empty.type.empty(), "empty path: empty result");

        Audio::remove();
        Miles::setApi(nullptr);
        AudioServices::setFileSystem(nullptr);
    }

    // ------------------------------------------------------------------------------------------------ 2. globals
    void testGlobals()
    {
        Sound2::setUnreferencedGlobalA(0x1234);
        Sound2::setUnreferencedGlobalB(-7);
        ACHECK(Sound2::getUnreferencedGlobalA() == 0x1234 && Sound2::getUnreferencedGlobalB() == -7, "store their argument");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    initFoundation();
    testGlobals();

    testSampleInformation();                       // installs / removes its own Audio
    std::printf("%d checks, %d failed\n", checks(), failures());
    return failures() ? 1 : 0;
}
