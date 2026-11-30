// ExtractIcon.cpp -- build tool of the SwgClientSetup reconstruction (not part of the original).
//
// The application icon (RT_GROUP_ICON 111 with its RT_ICON images) is a binary asset of SWGEmu_Setup.exe and is not kept in git. CMake runs
// this tool at build time to write it as an .ico file from the user's installed copy:
//   swg_setup_extract_icon <SWGEmu_Setup.exe> <output.ico>
// The executable is mapped as a data file only (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE): nothing of it runs.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

#pragma pack(push, 2)
struct GroupIconEntry   // GRPICONDIRENTRY
{
    BYTE width;
    BYTE height;
    BYTE colorCount;
    BYTE reserved;
    WORD planes;
    WORD bitCount;
    DWORD bytesInRes;
    WORD id;
};
struct GroupIconDir
{
    WORD reserved;
    WORD type;
    WORD count;
};
#pragma pack(pop)

int wmain(int argc, wchar_t **argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "usage: swg_setup_extract_icon <SWGEmu_Setup.exe> <output.ico>\n");
        return 2;
    }
    const HMODULE module = LoadLibraryExW(argv[1], nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!module)
    {
        std::fprintf(stderr, "cannot map %ls (%lu)\n", argv[1], GetLastError());
        return 1;
    }
    const HRSRC groupResource = FindResourceW(module, MAKEINTRESOURCEW(111), MAKEINTRESOURCEW(14));   // RT_GROUP_ICON
    if (!groupResource)
    {
        std::fprintf(stderr, "no RT_GROUP_ICON 111 in %ls\n", argv[1]);
        return 1;
    }
    const unsigned char *group = static_cast<const unsigned char *>(LockResource(LoadResource(module, groupResource)));
    const GroupIconDir *dir = reinterpret_cast<const GroupIconDir *>(group);
    const GroupIconEntry *entries = reinterpret_cast<const GroupIconEntry *>(group + sizeof(GroupIconDir));

    std::vector<unsigned char> out(sizeof(GroupIconDir) + dir->count * 16u);
    std::memcpy(out.data(), dir, sizeof(GroupIconDir));
    DWORD offset = static_cast<DWORD>(out.size());
    for (WORD i = 0; i < dir->count; ++i)
    {
        const HRSRC iconResource = FindResourceW(module, MAKEINTRESOURCEW(entries[i].id), MAKEINTRESOURCEW(3));   // RT_ICON
        if (!iconResource)
        {
            std::fprintf(stderr, "missing RT_ICON %u\n", entries[i].id);
            return 1;
        }
        const DWORD size = SizeofResource(module, iconResource);
        const unsigned char *image = static_cast<const unsigned char *>(LockResource(LoadResource(module, iconResource)));
        unsigned char *entry = out.data() + sizeof(GroupIconDir) + i * 16u;
        std::memcpy(entry, &entries[i], 12);       // width .. bytesInRes
        std::memcpy(entry + 8, &size, 4);
        std::memcpy(entry + 12, &offset, 4);       // ICONDIRENTRY::dwImageOffset
        out.insert(out.end(), image, image + size);
        offset += size;
    }
    FILE *file = nullptr;
    if (_wfopen_s(&file, argv[2], L"wb") != 0 || !file)
    {
        std::fprintf(stderr, "cannot write %ls\n", argv[2]);
        return 1;
    }
    const bool ok = std::fwrite(out.data(), 1, out.size(), file) == out.size();
    std::fclose(file);
    FreeLibrary(module);
    return ok ? 0 : 1;
}
