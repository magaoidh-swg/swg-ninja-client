// setup_unit_test.cpp -- logic-layer tests of SwgClientSetup (no windows).
//
// The expected values come from the behaviour of the original setup program and from fixed
// external facts (CRC-32/BZIP2 check value, the MFC CStringT argument clamping).
// Registry tests run inside SetupTest::RegistrySandbox (RegOverridePredefKey), and the
// test checks that the user's real SwgClient key is unchanged afterwards.
#include "ClientRegistry.h"
#include "CommandLine.h"
#include "HardwareInfo.h"
#include "LaunchChecks.h"
#include "Options.h"
#include "Reporting.h"
#include "SetupStrings.h"
#include "SetupTestSupport.h"
#include "SetupText.h"

#include <ctime>
#include <string>
#include <vector>

namespace
{
    using SetupTest::readFile;
    using SetupTest::writeFile;

    std::string asText(const std::vector<unsigned char> &bytes)
    {
        return std::string(bytes.begin(), bytes.end());
    }

    void testText()
    {
        using namespace SetupText;
        SETUP_CHECK_EQ(std::wstring(L"abc"), left(L"abcdef", 3));
        SETUP_CHECK_EQ(std::wstring(L""), left(L"abc", -1));
        SETUP_CHECK_EQ(std::wstring(L"abc"), left(L"abc", 10));
        SETUP_CHECK_EQ(std::wstring(L"ef"), right(L"abcdef", 2));
        SETUP_CHECK_EQ(std::wstring(L""), right(L"abc", -4));
        SETUP_CHECK_EQ(std::wstring(L"bcd"), mid(L"abcdef", 1, 3));
        SETUP_CHECK_EQ(std::wstring(L"def"), mid(L"abcdef", 3));
        SETUP_CHECK_EQ(std::wstring(L""), mid(L"abc", 1, -1));    // "[" alone: Mid(1, len - 2)
        SETUP_CHECK_EQ(std::wstring(L""), mid(L"abc", 7, 2));
        SETUP_CHECK_EQ(std::wstring(L"ab"), mid(L"abc", -3, 2));
        SETUP_CHECK_EQ(3LL, static_cast<long long>(find(L"a=b=c", L"=", 2)));
        SETUP_CHECK_EQ(-1LL, static_cast<long long>(find(L"abc", L"c", 4)));
        SETUP_CHECK_EQ(-1LL, static_cast<long long>(find(L"abc", L"=", 0)));
        SETUP_CHECK_EQ(-1LL, static_cast<long long>(find(L"abc", L'a', 3)));
        SETUP_CHECK_EQ(4LL, static_cast<long long>(reverseFind(L"a-b-c", L'-') + 1));
        SETUP_CHECK_EQ(std::wstring(L"a b"), trimRight(trimLeft(L" \t a b \r\n")));
        SETUP_CHECK_EQ(std::wstring(L"Dolby Surround"), removeChar(L"\"Dolby\" Surround\"", L'"'));
        SETUP_CHECK_EQ(12LL, static_cast<long long>(toInt(L"  12abc")));
        SETUP_CHECK_EQ(0LL, static_cast<long long>(toInt(L"true")));
        SETUP_CHECK_EQ(-7LL, static_cast<long long>(toInt(L"-7")));
        SETUP_CHECK_EQ(0x7fffffffLL, static_cast<long long>(toInt(L"99999999999")));   // wcstol saturates
        SETUP_CHECK_EQ(std::wstring(L"x 5 y"), format(L"x %i %s", 5, L"y"));

        SetupTest::TempDirectory dir(L"text");
        const std::string longLine(300, 'x');
        writeFile(dir.file(L"t.txt"), "one\r\n\r\n" + longLine + "\ntwo");
        TextFile file;
        SETUP_CHECK(file.open(dir.file(L"t.txt"), TextFile::Read));
        std::wstring line;
        SETUP_CHECK(file.readString(line) && line == L"one");
        SETUP_CHECK(file.readString(line) && line.empty());   // "\n" alone counts as a line (MFC returns TRUE)
        SETUP_CHECK(file.readString(line) && line == std::wstring(300, L'x'));
        SETUP_CHECK(file.readString(line) && line == L"two");
        SETUP_CHECK(!file.readString(line));
        file.close();
        TextFile out;
        SETUP_CHECK(out.open(dir.file(L"w.txt"), TextFile::Write));
        out.writeString(L"a\nb\n");
        out.close();
        SETUP_CHECK_EQ(std::string("a\r\nb\r\n"), asText(readFile(dir.file(L"w.txt"))));
    }

    void setHardware(int joysticks, int pixelShaderMajor, int memoryMb, const wchar_t *os)
    {
        HardwareInfo::reset();
        HardwareInfo::Data &d = HardwareInfo::data();
        d.numberOfJoysticks = joysticks;
        for (int i = 0; i < joysticks; ++i)
            d.joystickForceFeedback.push_back(i == 1 ? 1 : 0);
        d.pixelShaderMajor = pixelShaderMajor;
        d.physicalMemoryMb = memoryMb;
        d.operatingSystem = os;
    }

    void testOptionsReader()
    {
        SetupTest::TempDirectory dir(L"reader");
        setHardware(2, 2, 1024, L"Windows XP Service Pack 2");
        Options::reset();
        writeFile(dir.file(L"options.cfg"),
                  "# comment\r\n"
                  "[ClientAudio]\r\n\tdisableMiles=1\r\n\tsoundProvider=\"5.1 Speakers\"\r\n"
                  "[ClientDirectInput]\r\n\tuseJoystick=5\r\n\tskipIntro=1\r\n"            // useJoystick >= joysticks -> 0; skipIntro accepted (no break)
                  "[ClientGraphics]\r\n\talwaysSetMouseCursor=1\r\n\tdisableOptionTag=HIQL\r\n\tscreenWidth=1600\r\n\tuseHardwareMouseCursor=0\r\n"
                  "\twindowed = 1\r\n"                                                     // key "windowed " is not "windowed"
                  "[Direct3d9]\r\n\tmaxPixelShaderVersion=0x0104\r\n\tfullscreenRefreshRate=75\r\n"
                  "[ClientTerrain]\r\n\tdot3Terrain=0\r\n"
                  "[SharedGame]\r\n\tdefaultLocale=fr\r\n\tfontLocale=j5\r\n"
                  "[SharedFoundation]\r\n\tscreenHeight=1200\r\n"
                  "[ClientObject]\r\n\tskipL0=1\r\n");
        Options::load(0, dir.file(L"options.cfg"));
        const Options::State &s = Options::state();
        SETUP_CHECK(s.disableMiles);
        SETUP_CHECK_EQ(std::wstring(L"5.1 Speakers"), s.soundProvider);
        SETUP_CHECK_EQ(0LL, static_cast<long long>(s.useJoystick));
        SETUP_CHECK(s.skipIntro);
        SETUP_CHECK(!s.disableFastMouseCursor);       // [ClientGraphics] alwaysSetMouseCursor=1 -> (v == 0)
        SETUP_CHECK(s.disableMultiPass);
        SETUP_CHECK_EQ(1600LL, static_cast<long long>(s.screenWidth));
        SETUP_CHECK_EQ(1200LL, static_cast<long long>(s.screenHeight));
        SETUP_CHECK(s.disableHardwareMouseCursor);
        SETUP_CHECK(!s.windowed);
        SETUP_CHECK_EQ(1LL, static_cast<long long>(s.maxShaderMajor));
        SETUP_CHECK_EQ(4LL, static_cast<long long>(s.maxShaderMinor));
        SETUP_CHECK_EQ(75LL, static_cast<long long>(s.fullscreenRefreshRate));
        SETUP_CHECK(s.disableBumpMapping);
        SETUP_CHECK(s.localeSet);
        SETUP_CHECK_EQ(std::wstring(L"en"), s.defaultLocale);
        SETUP_CHECK_EQ(std::wstring(L"j5"), s.fontLocale);
        SETUP_CHECK(!s.lowDetailMeshes);              // [ClientObject] is ignored

        writeFile(dir.file(L"options.cfg"), "[ClientUserInterface]\n\talwaysSetMouseCursor=1\n");
        Options::load(0, dir.file(L"options.cfg"));
        SETUP_CHECK(Options::state().disableFastMouseCursor);

        // no file: the default locale follows the command line; Windows 98 / Me default to the software cursor
        Options::reset();
        setHardware(0, 0, 256, L"windows me");
        Options::load(1, dir.file(L"missing.cfg"));
        SETUP_CHECK_EQ(std::wstring(L"ja"), Options::state().defaultLocale);
        SETUP_CHECK_EQ(std::wstring(L"j5"), Options::state().fontLocale);
        SETUP_CHECK(!Options::state().localeSet);
        SETUP_CHECK(Options::state().disableHardwareMouseCursor);
    }

    void testOptionsWriter()
    {
        SetupTest::TempDirectory dir(L"writer");
        setHardware(0, 2, 1024, L"Windows XP");
        Options::reset();
        SETUP_CHECK(Options::save(dir.file(L"options.cfg")));
        SETUP_CHECK_EQ(std::string("# options.cfg - Please do not edit this auto-generated file.\r\n\r\n"
                                   "[ClientAudio]\r\n\tsoundProvider=\"Windows Speaker Configuration\"\r\n\r\n"
                                   "[ClientGraphics]\r\n\tuseHardwareMouseCursor=1\r\n\tscreenWidth=1024\r\n\tscreenHeight=768\r\n\tuseSafeRenderer=0\r\n\trasterMajor=7\r\n\r\n"
                                   "[SharedUtility]\r\n\tcache=misc/cache_large.iff\r\n"),
                       asText(readFile(dir.file(L"options.cfg"))));

        setHardware(2, 0, 300, L"Windows XP");
        Options::State &s = Options::state();
        s.useJoysticks = false;
        s.useJoystick = 1;
        s.enableForceFeedback = false;
        s.includeStationId = true;
        s.useSafeRenderer = true;
        s.maxShaderMajor = 1;
        s.maxShaderMinor = 2;   // neither 1.1 nor 1.4: written as 0
        s.disableBumpMapping = true;
        s.localeSet = true;
        s.defaultLocale = L"ja";
        s.fontLocale = L"j5";
        SETUP_CHECK(Options::save(dir.file(L"options.cfg")));
        SETUP_CHECK_EQ(std::string("# options.cfg - Please do not edit this auto-generated file.\r\n\r\n"
                                   "[ClientAudio]\r\n\tsoundProvider=\"Windows Speaker Configuration\"\r\n\r\n"
                                   "[ClientDirectInput]\r\n\tuseJoysticks=0\r\n\tenableForceFeedback=0\r\n\tuseJoystick=1\r\n\r\n"
                                   "[ClientGame]\r\n\tanonymousCrashReports=0\r\n\r\n"
                                   "[ClientGraphics]\r\n\tuseHardwareMouseCursor=1\r\n\tdisableOptionTag=DOT3\r\n\tscreenWidth=1024\r\n\tscreenHeight=768\r\n"
                                   "\tuseSafeRenderer=1\r\n\trasterMajor=5\r\n\r\n"
                                   "[ClientTerrain]\r\n\tdot3Terrain=0\r\n\r\n"
                                   "[Direct3d9]\r\n\tmaxVertexShaderVersion=0\r\n\tmaxPixelShaderVersion=0\r\n\r\n"
                                   "[SharedUtility]\r\n\tcache=misc/cache_medium.iff\r\n\r\n"
                                   "[SharedGame]\r\n\tdefaultLocale=ja\r\n\tfontLocale=j5\r\n"),
                       asText(readFile(dir.file(L"options.cfg"))));

        // a read-only options.cfg cannot be rewritten (InitInstance shows string 1111 then)
        SetFileAttributesW(dir.file(L"options.cfg").c_str(), FILE_ATTRIBUTE_READONLY);
        SETUP_CHECK(!Options::save(dir.file(L"options.cfg")));
        SetFileAttributesW(dir.file(L"options.cfg").c_str(), FILE_ATTRIBUTE_NORMAL);

        // round trip of everything the writer emits
        setHardware(3, 1, 2048, L"Windows XP");
        Options::reset();
        Options::State &t = Options::state();
        t.disableMiles = t.disableWorldPreloading = t.lowDetailTextures = t.lowDetailNormalMaps = t.disableMultiPass = t.allowTearing = true;
        t.disableFastMouseCursor = t.lowDetailMeshes = t.lowDetailCharacters = t.disableFileCaching = t.disableAsynchronousLoader = true;
        t.windowed = t.borderlessWindow = t.disableTextureBaking = t.disableLodManager = t.skipIntro = t.allowCustomerContact = true;
        t.screenWidth = 1920;
        t.screenHeight = 1080;
        t.fullscreenRefreshRate = 60;
        t.maxShaderMajor = 2;
        t.maxShaderMinor = 0;
        t.useJoystick = 2;
        t.soundProvider = L"Headphones";
        const Options::State before = t;
        SETUP_CHECK(Options::save(dir.file(L"options.cfg")));
        Options::reset();
        Options::load(0, dir.file(L"options.cfg"));
        const Options::State &after = Options::state();
        SETUP_CHECK(after.disableMiles && after.disableWorldPreloading && after.lowDetailTextures && after.lowDetailNormalMaps && after.disableMultiPass);
        SETUP_CHECK(after.allowTearing && after.disableFastMouseCursor && after.lowDetailMeshes && after.lowDetailCharacters && after.disableFileCaching);
        SETUP_CHECK(after.disableAsynchronousLoader && after.windowed && after.borderlessWindow && after.disableTextureBaking && after.disableLodManager);
        SETUP_CHECK(after.skipIntro && after.allowCustomerContact);
        SETUP_CHECK(after.screenWidth == before.screenWidth && after.screenHeight == before.screenHeight && after.fullscreenRefreshRate == 60);
        SETUP_CHECK(after.maxShaderMajor == 2 && after.maxShaderMinor == 0 && after.useJoystick == 2 && after.soundProvider == L"Headphones");
    }

    void testDescriptions()
    {
        HardwareInfo::reset();
        HardwareInfo::Data &d = HardwareInfo::data();
        d.numberOfPhysicalProcessors = 1;
        d.numberOfLogicalProcessors = 2;
        d.cpuVendor = L"GenuineIntel";
        d.cpuIdentifier = L"x86 Family 15 Model 2 Stepping 9";
        d.cpuSpeedMhz = 2800;
        d.physicalMemoryMb = 1024;
        d.numberOfCdDrives = 1;
        d.numberOfJoysticks = 1;
        d.videoDescription = L"RADEON 9800 PRO";
        d.videoVendorId = 0x1002;
        d.videoDeviceId = 0x4e48;
        d.videoDriverVersion = L"6.14.0010.6467";
        d.videoMemoryMb = 128;
        d.vertexShaderMajor = 2;
        d.pixelShaderMajor = 2;
        d.directXVersion = L"9.0c";
        d.operatingSystem = L"Windows XP Service Pack 2";
        d.trackIRVersion = 0x0402;
        SETUP_CHECK_EQ(std::wstring(L"Hardware Info Version: 5\nNumber of Processors: 1 physical, 2 logical\nCpu Vendor: GenuineIntel\n"
                                    L"Cpu Identifier: x86 Family 15 Model 2 Stepping 9\nCpu Speed: 2800 Mhz\nPhysical Memory Size: 1024 MB\nCD: 1\nDVD: 0\n"
                                    L"Joysticks: 1\nJoysticks: 1\nFlightSticks: 0\nGamePads: 0\nVideo Description: RADEON 9800 PRO\n"
                                    L"Video Identifier: 0x1002[v], 0x4E48[d]\nVideo Driver Version: 6.14.0010.6467\nVideo Memory Size: 128 MB\n"
                                    L"Vertex Shader Version: 2.0\nPixel Shader Version: 2.0\nDirectX Version: 9.0c\nOperating System: Windows XP Service Pack 2\n"
                                    L"BITS: unknown\ntrackIR Version: 4.2\n"),
                       HardwareInfo::getHardwareInformationText());
        d.trackIRVersion = 0;
        SETUP_CHECK_EQ(std::wstring(L"Not supported"), HardwareInfo::getTrackIRVersionString());

        Options::reset();
        Options::state().useJoystick = 0;
        SETUP_CHECK_EQ(std::wstring(L"User Info Version: 1\nAudio: enabled\nDOT3: enabled\nHW mouse cursor: enabled\nHIQL: enabled\nSafe renderer: no\n"
                                    L"Screen width: 1024\nScreen height: 768\nWindowed: no\nBorderless windowed: no\nTexture baking: enabled\n"
                                    L"UseJoysticks: enabled\nUseForceFeedback: enabled\n"),
                       Options::getUserInformationText());

        // CRC-32/BZIP2 check value
        SETUP_CHECK_EQ(0xFC891918LL, static_cast<long long>(HardwareInfo::crc32("123456789")));
        SETUP_CHECK_EQ(0LL, static_cast<long long>(HardwareInfo::crc32("")));

        std::vector<std::wstring> speakers;
        HardwareInfo::addSpeakerConfigurations(speakers);
        SETUP_CHECK_EQ(9LL, static_cast<long long>(speakers.size()));
        SETUP_CHECK_EQ(std::wstring(L"Windows Speaker Configuration"), speakers.front());
        SETUP_CHECK_EQ(std::wstring(L"Dolby Surround"), speakers.back());

        const HardwareInfo::DisplayMode m1080 = { 1920, 1080, 60, 22 };
        const HardwareInfo::DisplayMode m4k = { 3840, 2160, 60, 22 };
        const HardwareInfo::DisplayMode m800 = { 800, 600, 60, 22 };
        const HardwareInfo::DisplayMode m144 = { 1920, 1080, 144, 22 };
        const HardwareInfo::DisplayMode m1024 = { 1024, 768, 75, 22 };
        SETUP_CHECK(HardwareInfo::keepDisplayMode(256, m1080));
        SETUP_CHECK(!HardwareInfo::keepDisplayMode(256, m4k));
        SETUP_CHECK(!HardwareInfo::keepDisplayMode(256, m800));
        SETUP_CHECK(!HardwareInfo::keepDisplayMode(256, m144));
        SETUP_CHECK(!HardwareInfo::keepDisplayMode(48, m1080));
        SETUP_CHECK(HardwareInfo::keepDisplayMode(16, m1024));
    }

    void testCommandLine()
    {
        CommandLineInfo2 info;
        wchar_t program[] = L"SwgClientSetup_r.exe";
        wchar_t a1[] = L"--";
        wchar_t a2[] = L"-s";
        wchar_t a3[] = L"Station";
        wchar_t a4[] = L"sessionId=abc";
        wchar_t a5[] = L"stationId=42";
        wchar_t a6[] = L"subscriptionFeatures=1";
        wchar_t a7[] = L"gameFeatures=16";
        wchar_t a8[] = L"locale=ja";
        wchar_t *argv[] = { program, a1, a2, a3, a4, a5, a6, a7, a8 };
        info.parseCommandLine(9, argv);
        SETUP_CHECK_EQ(7LL, static_cast<long long>(info.getNumberOfParameters()));
        SETUP_CHECK_EQ(0LL, static_cast<long long>(info.getMissingStationParameters()));
        SETUP_CHECK(!info.getDebugExitPoll());
        CommandLineInfo2 empty;
        empty.parseCommandLine(1, argv);
        SETUP_CHECK_EQ(0LL, static_cast<long long>(empty.getNumberOfParameters()));

        const std::wstring line = L"-- -s Station sessionId=abc stationId=42 gameFeatures=19 locale=ja5";
        SETUP_CHECK_EQ(1LL, static_cast<long long>(CommandLine::getLocaleIndex(line)));
        SETUP_CHECK(CommandLine::getGameFeaturesBit4(line));
        SETUP_CHECK(!CommandLine::getGameFeaturesBit4(L"gameFeatures=15"));
        SETUP_CHECK(!CommandLine::getGameFeaturesBit4(L""));
        SETUP_CHECK_EQ(std::wstring(L"42"), CommandLine::getStationId(line));
        SETUP_CHECK_EQ(std::wstring(L"0"), CommandLine::getStationId(L"locale=en"));
        SETUP_CHECK_EQ(0LL, static_cast<long long>(CommandLine::getLocaleIndex(L"locale=en")));
    }

    void testLaunchChecks()
    {
        using namespace LaunchChecks;
        SETUP_CHECK(isDirectXTooOld(8, 'c'));
        SETUP_CHECK(isDirectXTooOld(9, 'b'));
        SETUP_CHECK(isDirectXTooOld(12, ' '));   // DxDiag on current Windows: "12.0 " -> the launcher refuses (original behaviour)
        SETUP_CHECK(!isDirectXTooOld(9, 'c'));
        SETUP_CHECK(getDriverWarning(0x1002, 0x4e48, 6467) == DW_atiOld);
        SETUP_CHECK(getDriverWarning(0x1002, 0x4e48, 6468) == DW_none);
        SETUP_CHECK(getDriverWarning(0x10de, 0x0100, 2750) == DW_nvidiaVeryOld);
        SETUP_CHECK(getDriverWarning(0x10de, 0x0202, 5216) == DW_nvidiaCombination);
        SETUP_CHECK(getDriverWarning(0x10de, 0x0210, 5216) == DW_none);
        SETUP_CHECK(getDriverWarning(0x8086, 0x0202, 5216) == DW_none);
        SETUP_CHECK_EQ(std::string("NVidia 5216"), std::string(getDriverWarningText(DW_nvidiaCombination).registryValue));

        SETUP_CHECK(isBelowRecommended(499, 3000, 256));
        SETUP_CHECK(!isBelowRecommended(500, 900, 28));
        SETUP_CHECK(isBelowMinimum(false, 249, 3000, 256));
        SETUP_CHECK(!isBelowMinimum(false, 250, 3000, 256));
        SETUP_CHECK(isBelowMinimum(true, 499, 3000, 256));
        SETUP_CHECK(isBelowMinimum(false, 4096, 899, 256));
        const std::wstring message = getRequirementsMessage(true, 256, 0, 16, 2);
        SETUP_CHECK_EQ(std::wstring(L"Your computer may not meet the minimum requirements necessary in order to run Star Wars Galaxies, which requires at least:\n\n"
                                    L"- Windows 98SE/ME/2000/XP\n- 512 MB of physical memory (detected 256 MB)\n- 900 MHz processor (detected <Unknown> MHz)\n"
                                    L"- 32 MB of video memory (detected 16 MB)\n- 250 MB of free disk space\n- DirectX 9\n\n"
                                    L"The application will continue to run, but we cannot guarantee stability or performance.\n\n"
                                    L"This message will no longer display unless a machine configuration change is detected."),
                       message);
        const std::wstring recommended = getRequirementsMessage(false, 4096, 3000, 256, 0);
        SETUP_CHECK(recommended.find(L"(detected") == std::wstring::npos);
        SETUP_CHECK(recommended.find(L"Your computer meets the minimum requirements") == 0);
        SETUP_CHECK(recommended.find(L"This message will no longer display") == std::wstring::npos);
    }

    struct RealKeySnapshot
    {
        bool exists = false;
        std::vector<std::wstring> values;
    };

    RealKeySnapshot snapshotRealKey()
    {
        // read-only look at the user's real key (before any RegOverridePredefKey): the tests must leave it untouched
        RealKeySnapshot snapshot;
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, ClientRegistry::getKeyName(), 0, KEY_READ, &key) != ERROR_SUCCESS)
            return snapshot;
        snapshot.exists = true;
        for (DWORD i = 0;; ++i)
        {
            wchar_t name[256];
            DWORD nameLength = 256;
            BYTE data[64];
            DWORD dataLength = sizeof(data);
            DWORD type = 0;
            if (RegEnumValueW(key, i, name, &nameLength, nullptr, &type, data, &dataLength) != ERROR_SUCCESS)
                break;
            std::wstring entry = name;
            for (DWORD k = 0; k < dataLength; ++k)
                entry += SetupText::format(L"%02x", data[k]);
            snapshot.values.push_back(entry);
        }
        RegCloseKey(key);
        return snapshot;
    }

    class RecordingUi : public Reporting::CrashUi
    {
    public:
        int begun = 0;
        int steps = 0;
        std::wstring progressText;
        std::wstring message;
        void beginProgress(int count) override { begun = count; }
        void setProgressText(const std::wstring &text) override { progressText = text; }
        bool stepAndCheckCancel() override
        {
            ++steps;
            return false;
        }
        void endProgress() override {}
        void showCrashMessage(const std::wstring &text) override { message = text; }
    };

    void testRegistryAndReporting()
    {
        const RealKeySnapshot before = snapshotRealKey();
        {
            SetupTest::RegistrySandbox sandbox(L"setup_unit_test");
            SETUP_CHECK(sandbox.ok());
            if (!sandbox.ok())
                return;
            SETUP_CHECK(!ClientRegistry::hasValue(L"SendHardwareInformation"));
            SETUP_CHECK(!ClientRegistry::getSendCrashLogs());
            ClientRegistry::setSendCrashLogs(true);
            ClientRegistry::setSendHardwareInformation(false);
            SETUP_CHECK(ClientRegistry::getSendCrashLogs());
            SETUP_CHECK(ClientRegistry::hasValue(L"SendHardwareInformation"));
            SETUP_CHECK(!ClientRegistry::getSendHardwareInformation());
            ClientRegistry::setValue(L"MachineRequirementsDisplayCount", 2);
            SETUP_CHECK_EQ(2LL, static_cast<long long>(ClientRegistry::getValue(L"MachineRequirementsDisplayCount")));

            // hardware survey: off -> only the hardware checksum is stored and the display count reset
            setHardware(0, 2, 1024, L"Windows XP");
            Options::reset();
            Reporting::sendHardwareInformation(L"stationId=7");
            const unsigned long hardwareCrc = HardwareInfo::crc32(SetupText::toAnsi(HardwareInfo::getHardwareInformationText()).c_str());
            SETUP_CHECK_EQ(static_cast<long long>(hardwareCrc), static_cast<long long>(ClientRegistry::getValue(L"HardwareInformationCrc")));
            SETUP_CHECK_EQ(0LL, static_cast<long long>(ClientRegistry::getValue(L"MachineRequirementsDisplayCount")));
            // on: the stored value ends up being the hardware-only checksum again after every run (original ping-pong)
            ClientRegistry::setSendHardwareInformation(true);
            ClientRegistry::setValue(L"MachineRequirementsDisplayCount", 1);
            Reporting::sendHardwareInformation(L"stationId=7");
            SETUP_CHECK_EQ(static_cast<long long>(hardwareCrc), static_cast<long long>(ClientRegistry::getValue(L"HardwareInformationCrc")));
            SETUP_CHECK_EQ(0LL, static_cast<long long>(ClientRegistry::getValue(L"MachineRequirementsDisplayCount")));

            // crash dumps
            SetupTest::TempDirectory dir(L"crash");
            writeFile(dir.file(L"SwgClient_r.exe-0.100001-1.txt"), "header\r\nunknown: FATAL 12345678: boom\r\nmore\r\n");
            writeFile(dir.file(L"SwgClient_r.exe-0.100001-1.mdmp"), "MDMP");
            writeFile(dir.file(L"SwgClient_r.exe-5.1-2.log"), "log");
            writeFile(dir.file(L"SwgClient_r.exe-5.1-2.txt"), "no fatal line\r\n");
            writeFile(dir.file(L"SwgClient_x.exe-1.1-3.txt"), "pattern SwgClient_?.exe matches");
            writeFile(dir.file(L"other.txt"), "untouched");
            SetFileAttributesW(dir.file(L"SwgClient_r.exe-5.1-2.txt").c_str(), FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_READONLY);
            SETUP_CHECK_EQ(3LL, static_cast<long long>(Reporting::findCrashDumps().size()));
            SETUP_CHECK(Reporting::shouldSendCrash(L"SwgClient_r.exe-0.100001-1"));
            SETUP_CHECK(!Reporting::shouldSendCrash(L"SwgClient_r.exe-5.1-2"));
            const std::vector<std::string> args = Reporting::buildMailArguments("to@x", "from@x", "subject", "body", { "a.mdmp", "a.log" });
            SETUP_CHECK_EQ(17LL, static_cast<long long>(args.size()));
            SETUP_CHECK_EQ(std::string("-smtphost"), args[5]);
            SETUP_CHECK_EQ(std::string("2525"), args[8]);
            SETUP_CHECK_EQ(std::string("a.log"), args[16]);

            RecordingUi ui;
            struct tm stamp = {};
            stamp.tm_year = 105;
            stamp.tm_mon = 5;
            stamp.tm_mday = 7;
            stamp.tm_hour = 13;
            stamp.tm_min = 45;
            stamp.tm_isdst = -1;
            Reporting::processCrashDumps(&ui, static_cast<int64_t>(_mktime64(&stamp)));
            SETUP_CHECK_EQ(3LL, static_cast<long long>(ui.begun));
            SETUP_CHECK_EQ(3LL, static_cast<long long>(ui.steps));
            SETUP_CHECK_EQ(std::wstring(L"Sending 3 log(s)..."), ui.progressText);
            SETUP_CHECK(ui.message.find(L"We have detected a client crash.") == 0);
            SETUP_CHECK(Reporting::findCrashDumps().empty());
            SETUP_CHECK(GetFileAttributesW(dir.file(L"other.txt").c_str()) != INVALID_FILE_ATTRIBUTES);
            SETUP_CHECK_EQ(std::string("-- 2005-06-07 13:45 sent\r\nSwgClient_r.exe-0.100001-1.txt unknown: FATAL 12345678: boom\r\n"
                                       "SwgClient_r.exe-5.1-2.txt unknown\r\nSwgClient_x.exe-1.1-3.txt unknown\r\n\r\n"),
                           asText(readFile(dir.file(L"minidump.log"))));
        }
        const RealKeySnapshot after = snapshotRealKey();
        SETUP_CHECK(before.exists == after.exists && before.values == after.values);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    struct Section
    {
        const char *name;
        void (*run)();
    };
    const Section sections[] = { { "text semantics", testText },          { "options.cfg reader", testOptionsReader },
                                 { "options.cfg writer", testOptionsWriter }, { "descriptions", testDescriptions },
                                 { "command line", testCommandLine },     { "launch checks", testLaunchChecks },
                                 { "registry and reporting", testRegistryAndReporting } };
    for (const Section &section : sections)
    {
        std::printf("== %s\n", section.name);
        section.run();
    }
    return SetupTest::summary("setup_unit_test");
}
