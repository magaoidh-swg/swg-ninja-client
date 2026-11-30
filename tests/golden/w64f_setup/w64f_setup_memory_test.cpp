// w64f_setup_memory_test.cpp -- the memory figures of the setup's first tab ("Physical Memory", "Video Memory") and of the Advanced tab ("Game Memory
// Size").  x64: the real values (GlobalMemoryStatusEx, no 4 GB cap; the Game Memory Size limited by the address space only).
// x86: the original's values (GlobalMemoryStatus, capped).
#include "HardwareInfo.h"
#include "Options.h"
#include "SetupTestSupport.h"

int main()
{
    MEMORYSTATUSEX ex = {};
    ex.dwLength = sizeof(ex);
    SETUP_CHECK(GlobalMemoryStatusEx(&ex) != 0);
    const unsigned long long realMb = ex.ullTotalPhys >> 20;
    MEMORYSTATUS legacy = {};
    legacy.dwLength = sizeof(legacy);
    GlobalMemoryStatus(&legacy);
    std::printf("physical memory: %llu MB real, %lu MB through GlobalMemoryStatus\n", realMb, static_cast<unsigned long>(legacy.dwTotalPhys >> 20));

    const long long physical = HardwareInfo::detectPhysicalMemoryMb();
    const long long game = Options::getGameMemorySizeMb();
#ifdef _WIN64
    SETUP_CHECK_EQ(static_cast<long long>(realMb), physical);   // not capped
    long long expected = static_cast<long long>(realMb * 3 / 4);
    if (expected < 250)
        expected = 250;
    const long long addressSpaceMb = static_cast<long long>(ex.ullTotalVirtual >> 20);
    if (expected > addressSpaceMb)
        expected = addressSpaceMb;
    SETUP_CHECK_EQ(expected, game);
    if (realMb > 4096)
    {
        SETUP_CHECK(physical > 4095);
        SETUP_CHECK(game > 2000);   // the 32-bit limit is gone
    }
    const int video = HardwareInfo::detectDedicatedVideoMemoryMb();
    std::printf("dedicated video memory (DXGI): %d MB\n", video);
    SETUP_CHECK(video >= 0);
    // the MB figures format without overflow
    HardwareInfo::reset();
    HardwareInfo::data().physicalMemoryMb = 0x7fffffff;
    SETUP_CHECK(HardwareInfo::getHardwareInformationText().find(L"Physical Memory Size: 2147483647 MB") != std::wstring::npos);
#else
    SETUP_CHECK_EQ(static_cast<long long>(legacy.dwTotalPhys >> 20), physical);   // the original's call
    SETUP_CHECK_EQ(static_cast<long long>(Options::getGameMemorySize() / (1024 * 1024)), game);
    SETUP_CHECK(game <= 2000);   // 0x7d000000 bytes
    SETUP_CHECK_EQ(0LL, static_cast<long long>(HardwareInfo::detectDedicatedVideoMemoryMb()));
#endif
    return SetupTest::summary("w64f_setup_memory_test");
}
