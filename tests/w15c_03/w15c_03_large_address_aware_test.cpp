// Checks that the SwgClient executable (given as argv[1]) has IMAGE_FILE_LARGE_ADDRESS_AWARE (0x0020) set in its COFF characteristics.
#include <cstdint>
#include <cstdio>
#include <fstream>

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: exe\n"); return 2; }
    std::ifstream f(argv[1], std::ios::binary);
    if (!f) { std::printf("cannot open %s\n", argv[1]); return 2; }
    uint32_t peOffset = 0;
    f.seekg(0x3c); f.read(reinterpret_cast<char *>(&peOffset), 4);
    char sig[4] = {};
    f.seekg(peOffset); f.read(sig, 4);
    if (sig[0] != 'P' || sig[1] != 'E') { std::printf("not a PE file\n"); return 2; }
    uint16_t characteristics = 0;
    f.seekg(peOffset + 4 + 18); f.read(reinterpret_cast<char *>(&characteristics), 2);
    std::printf("characteristics 0x%04x\n", characteristics);
    if (!(characteristics & 0x20)) { std::printf("FAIL: IMAGE_FILE_LARGE_ADDRESS_AWARE not set\n"); return 1; }
    std::printf("PASS\n");
    return 0;
}
