// w64c_02_abi_names_test.cpp -- the exe <-> graphics plugin export names on both architectures.
//
// The plugin binds the exe's services by MSVC-mangled names; x64 mangles the same declarations differently, so the names have an
// x64 set (src/client/graphics/ClientGraphics/DllExportNames.h).  This test checks, on the architecture it is built for:
//   1. the list: 53 names; the x86 column is exactly the original's list (DllExportServices.inc), in its order;
//      every SWG_DLLEXPORT_<id> macro is the list's name of this architecture
//   2. the x64 names are the same declarations: dbghelp's undecoration of the x64 name equals the undecoration of the x86 name and the original's
//      demangled text (DllExportServices.inc) once the two differences of the x64 ABI are taken out (a member is __cdecl instead of __thiscall, pointers
//      and `this` carry __ptr64)
//   3. this exe -- which links the same export surface as every program that hosts the plugin (DllExportAbi.cpp and the stand-ins) -- exports every name
//      of its architecture (GetProcAddress on itself)
//   4. --exe <SwgClient_r.exe>: the client's export directory (read from the file) holds every name of its architecture, and on x64 the x87 control word
//      export Recon_GetX87ControlWord (on x86 it must not: the x86 exe keeps its exports)
//   5. --plugin <recon_s207_r.dll>: the plugin file holds, as strings, the 29 names resolveServices looks up in this architecture's form and (x64) none of
//      their x86 forms
//   6. x64: Recon_GetX87ControlWord of this exe returns this module's software x87 control word (X87::setControlWord, normalised as the hardware does),
//      and Recon_SetX87ControlWord loads it (both exported by the x64 exe and looked up by the x64 plugin; neither on x86)
// Exit code 0 = pass, 1 = fail.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>

#include "DllExportNames.h"
#include "X87Precision.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    struct Name
    {
        const char *id;
        const char *x86;
        const char *x64;
        const char *macro;      // SWG_DLLEXPORT_<id>
    };
#define SWG_W64C02_NAME(id, x86, x64) { #id, x86, x64, SWG_DLLEXPORT_##id },
    const Name kNames[] = { SWG_DLLEXPORT_NAME_LIST(SWG_W64C02_NAME) };
#undef SWG_W64C02_NAME

    struct Original
    {
        const char *mangled;
        const char *demangled;
    };
#define DLLEXPORT_IMPL(mangled, demangled, conv, impl) { mangled, demangled },
#define DLLEXPORT_CLASS(mangled, demangled, conv) { mangled, demangled },
#define DLLEXPORT_STUB(mangled, demangled, conv, stub) { mangled, demangled },
    const Original kOriginal[] = {
#include "DllExportServices.inc"
    };
#undef DLLEXPORT_IMPL
#undef DLLEXPORT_CLASS
#undef DLLEXPORT_STUB

#if defined(_M_X64)
    const bool kX64 = true;
#else
    const bool kX64 = false;
#endif
    const char *archName(const Name &n) { return kX64 ? n.x64 : n.x86; }

    // the declaration a mangled name stands for, with the two x64 differences taken out: "__ptr64" dropped, "__thiscall" read as "__cdecl", spaces collapsed
    std::string normalise(std::string s)
    {
        for (size_t p; (p = s.find("__ptr64")) != std::string::npos;)
            s.erase(p, 7);
        for (size_t p; (p = s.find("__thiscall")) != std::string::npos;)
            s.replace(p, 10, "__cdecl");
        std::string out;
        for (char c : s)
        {
            if (c == ' ' && (out.empty() || out.back() == ' '))
                continue;
            out += c;
        }
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        // "char const * ,..." and "char const *,..." (a dropped __ptr64 before a comma or parenthesis)
        for (size_t p; (p = out.find(" ,")) != std::string::npos;)
            out.erase(p, 1);
        for (size_t p; (p = out.find(" )")) != std::string::npos;)
            out.erase(p, 1);
        return out;
    }
    std::string undecorate(const char *mangled)
    {
        char buffer[1024] = "";
        if (UnDecorateSymbolName(mangled, buffer, sizeof(buffer), UNDNAME_COMPLETE) == 0)
            return std::string("<undecoration failed: ") + mangled + ">";
        return buffer;
    }

    // ---- a PE file's export names (PE32 and PE32+), read from the file -----------------------------------------------------------------------
    bool readFile(const std::string &path, std::vector<unsigned char> &out)
    {
        FILE *f = std::fopen(path.c_str(), "rb");
        if (!f)
            return false;
        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        out.resize(size > 0 ? static_cast<size_t>(size) : 0);
        const size_t got = out.empty() ? 0 : std::fread(&out[0], 1, out.size(), f);
        std::fclose(f);
        return got == out.size();
    }
    template <class T> bool readAt(const std::vector<unsigned char> &image, size_t offset, T &value)
    {
        if (offset + sizeof(T) > image.size())
            return false;
        std::memcpy(&value, &image[offset], sizeof(T));
        return true;
    }
    bool exportNames(const std::vector<unsigned char> &image, std::vector<std::string> &names, WORD &machine)
    {
        IMAGE_DOS_HEADER dos;
        if (!readAt(image, 0, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE)
            return false;
        DWORD signature = 0;
        IMAGE_FILE_HEADER file;
        if (!readAt(image, static_cast<size_t>(dos.e_lfanew), signature) || signature != IMAGE_NT_SIGNATURE ||
            !readAt(image, static_cast<size_t>(dos.e_lfanew) + 4, file))
            return false;
        machine = file.Machine;
        const size_t optional = static_cast<size_t>(dos.e_lfanew) + 4 + sizeof(IMAGE_FILE_HEADER);
        WORD magic = 0;
        if (!readAt(image, optional, magic))
            return false;
        IMAGE_DATA_DIRECTORY directory = {};
        if (magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        {
            IMAGE_OPTIONAL_HEADER32 h;
            if (!readAt(image, optional, h)) return false;
            directory = h.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        }
        else if (magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        {
            IMAGE_OPTIONAL_HEADER64 h;
            if (!readAt(image, optional, h)) return false;
            directory = h.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        }
        else
            return false;
        const size_t sections = optional + file.SizeOfOptionalHeader;
        auto offsetOf = [&](DWORD rva, size_t &offset) {
            for (WORD i = 0; i < file.NumberOfSections; ++i)
            {
                IMAGE_SECTION_HEADER s;
                if (!readAt(image, sections + i * sizeof(IMAGE_SECTION_HEADER), s))
                    return false;
                const DWORD size = s.Misc.VirtualSize > s.SizeOfRawData ? s.Misc.VirtualSize : s.SizeOfRawData;
                if (rva >= s.VirtualAddress && rva < s.VirtualAddress + size)
                {
                    offset = static_cast<size_t>(rva - s.VirtualAddress) + s.PointerToRawData;
                    return true;
                }
            }
            return false;
        };
        if (directory.VirtualAddress == 0)
            return true;                                                     // no exports
        size_t at = 0;
        IMAGE_EXPORT_DIRECTORY exports;
        if (!offsetOf(directory.VirtualAddress, at) || !readAt(image, at, exports))
            return false;
        size_t namesAt = 0;
        if (exports.NumberOfNames && !offsetOf(exports.AddressOfNames, namesAt))
            return false;
        for (DWORD i = 0; i < exports.NumberOfNames; ++i)
        {
            DWORD rva = 0;
            size_t nameAt = 0;
            if (!readAt(image, namesAt + i * 4, rva) || !offsetOf(rva, nameAt))
                return false;
            std::string n;
            while (nameAt < image.size() && image[nameAt])
                n += static_cast<char>(image[nameAt++]);
            names.push_back(n);
        }
        return true;
    }
    bool contains(const std::vector<std::string> &v, const std::string &s)
    {
        for (const std::string &x : v)
            if (x == s)
                return true;
        return false;
    }
    bool hasString(const std::vector<unsigned char> &image, const std::string &s)
    {
        // the name, ended by NUL, and not the tail of a longer string: the byte before it is not printable.  (Not "NUL before it": the linker
        // may place the literal right after other data, for example a table that ends in 0xFF.)
        std::string needle(s);
        needle += '\0';
        for (auto it = image.begin(); (it = std::search(it, image.end(), needle.begin(), needle.end())) != image.end(); ++it)
        {
            if (it == image.begin())
                return true;
            const unsigned char before = *(it - 1);
            if (before < 0x21 || before > 0x7E)
                return true;
        }
        return false;
    }

    // the 29 names Direct3d9Support.cpp resolveServices looks up (the rest of the 53 are imported by the original plugins only)
    const char *const kResolvedByThePlugin[] = {
        "ReportPrintf", "ReportSetFlags", "Warning", "Fatal", "CrashReportInformationAddStaticText", "ConfigFileGetKeyBool", "ConfigFileGetKeyInt",
        "ConfigSharedFoundationGetVerboseHardwareLogging", "GraphicsSetLastError", "TextureFormatInfoSetSupported", "MemoryManagerAllocate",
        "MemoryManagerFree", "StaticIndexBufferConstructor", "ObjectGetTransformObjectToWorld", "TextureFetch", "TextureRelease",
        "TextureFormatInfoGetInfo", "ExitChainIsFataling", "StaticShaderContainsPrecalculatedVertexLighting", "StaticShaderGetAlphaTestReferenceValue",
        "StaticShaderGetMaterial", "StaticShaderGetStencilReferenceValue", "StaticShaderGetTextureCoordinateSet", "StaticShaderGetTextureData",
        "StaticShaderGetTextureFactor", "StaticShaderGetTextureScroll", "MaterialConstructor", "MaterialDestructor", "TreeFileOpen",
    };
    const Name *byId(const char *id)
    {
        for (const Name &n : kNames)
            if (std::strcmp(n.id, id) == 0)
                return &n;
        return nullptr;
    }
}

int main(int argc, char **argv)
{
    std::string exePath, pluginPath;
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::strcmp(argv[i], "--exe") == 0) exePath = argv[++i];
        else if (std::strcmp(argv[i], "--plugin") == 0) pluginPath = argv[++i];
    }
    std::printf("w64c_02_abi_names_test (%s)\n", kX64 ? "x64" : "x86");

    // 1. the list against the original's
    const size_t count = sizeof(kNames) / sizeof(kNames[0]);
    const size_t originals = sizeof(kOriginal) / sizeof(kOriginal[0]);
    check(count == 53, "DllExportNames.h lists " + std::to_string(count) + " names, the original plugins import 53");
    check(originals == 53, "DllExportServices.inc lists " + std::to_string(originals) + " names");
    for (size_t i = 0; i < count && i < originals; ++i)
    {
        check(std::strcmp(kNames[i].x86, kOriginal[i].mangled) == 0,
              std::string("x86 name ") + std::to_string(i) + " " + kNames[i].x86 + " is not the original's " + kOriginal[i].mangled);
        check(std::strcmp(kNames[i].macro, archName(kNames[i])) == 0, std::string("SWG_DLLEXPORT_") + kNames[i].id + " is not the list's name of this architecture");
    }

    // 2. the x64 names declare the same functions
    int undecorated = 0;
    for (size_t i = 0; i < count && i < originals; ++i)
    {
        const std::string a = normalise(undecorate(kNames[i].x86));
        const std::string b = normalise(undecorate(kNames[i].x64));
        const std::string o = normalise(kOriginal[i].demangled);
        check(a == o, std::string("x86 ") + kNames[i].id + ": \"" + a + "\" vs the original's \"" + o + "\"");
        check(b == o, std::string("x64 ") + kNames[i].id + ": \"" + b + "\" vs the original's \"" + o + "\"");
        if (a == o && b == o)
            ++undecorated;
    }
    std::printf("undecorated: %d of %zu x64 names declare the original's function (x86 name, the original's text)\n", undecorated, count);

    // 3. this exe exports every name of its architecture
    HMODULE self = GetModuleHandleA(nullptr);
    int exported = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const bool found = GetProcAddress(self, archName(kNames[i])) != nullptr;
        check(found, std::string("this exe does not export ") + archName(kNames[i]));
        exported += found ? 1 : 0;
        if (kX64 && std::strcmp(kNames[i].x86, kNames[i].x64) != 0)
            check(GetProcAddress(self, kNames[i].x86) == nullptr, std::string("the x64 exe exports the x86 name ") + kNames[i].x86);
    }
    std::printf("this exe: %d of %zu names of this architecture exported\n", exported, count);
    check((GetProcAddress(self, SWG_RECON_X87_CONTROL_WORD_EXPORT) != nullptr) == kX64,
          std::string(SWG_RECON_X87_CONTROL_WORD_EXPORT) + (kX64 ? " is missing on x64" : " must not be exported on x86"));
    check((GetProcAddress(self, SWG_RECON_SET_X87_CONTROL_WORD_EXPORT) != nullptr) == kX64,
          std::string(SWG_RECON_SET_X87_CONTROL_WORD_EXPORT) + (kX64 ? " is missing on x64" : " must not be exported on x86"));

    // 4. the client's export directory
    if (!exePath.empty())
    {
        std::vector<unsigned char> image;
        std::vector<std::string> names;
        WORD machine = 0;
        if (!readFile(exePath, image))
            check(false, "cannot read " + exePath);
        else if (!exportNames(image, names, machine))
            check(false, "cannot parse the export directory of " + exePath);
        else
        {
            check(machine == (kX64 ? IMAGE_FILE_MACHINE_AMD64 : IMAGE_FILE_MACHINE_I386), "the client is not built for this architecture");
            int found = 0;
            for (size_t i = 0; i < count; ++i)
            {
                const bool has = contains(names, archName(kNames[i]));
                check(has, std::string("the client does not export ") + archName(kNames[i]));
                found += has ? 1 : 0;
            }
            check(contains(names, SWG_RECON_X87_CONTROL_WORD_EXPORT) == kX64,
                  std::string("the client ") + (kX64 ? "does not export " : "exports ") + SWG_RECON_X87_CONTROL_WORD_EXPORT);
            check(contains(names, SWG_RECON_SET_X87_CONTROL_WORD_EXPORT) == kX64,
                  std::string("the client ") + (kX64 ? "does not export " : "exports ") + SWG_RECON_SET_X87_CONTROL_WORD_EXPORT);
            std::printf("client %s: %zu exports, %d of %zu names of this architecture\n", exePath.c_str(), names.size(), found, count);
        }
    }

    // 5. the plugin binary looks the names up in this architecture's form
    if (!pluginPath.empty())
    {
        std::vector<unsigned char> image;
        if (!readFile(pluginPath, image))
            check(false, "cannot read " + pluginPath);
        else
        {
            int found = 0;
            for (const char *id : kResolvedByThePlugin)
            {
                const Name *n = byId(id);
                check(n != nullptr, std::string("no list entry ") + id);
                if (!n)
                    continue;
                const bool has = hasString(image, archName(*n));
                check(has, std::string("the plugin does not hold the name ") + archName(*n));
                found += has ? 1 : 0;
                if (kX64 && std::strcmp(n->x86, n->x64) != 0)
                    check(!hasString(image, n->x86), std::string("the x64 plugin still looks up the x86 name ") + n->x86);
            }
            check(hasString(image, SWG_RECON_X87_CONTROL_WORD_EXPORT) == kX64,
                  std::string("the plugin ") + (kX64 ? "does not look up " : "looks up ") + SWG_RECON_X87_CONTROL_WORD_EXPORT);
            check(hasString(image, SWG_RECON_SET_X87_CONTROL_WORD_EXPORT) == kX64,
                  std::string("the plugin ") + (kX64 ? "does not look up " : "looks up ") + SWG_RECON_SET_X87_CONTROL_WORD_EXPORT);
            std::printf("plugin %s: %d of %zu resolved names in this architecture's form\n", pluginPath.c_str(), found,
                        sizeof(kResolvedByThePlugin) / sizeof(kResolvedByThePlugin[0]));
        }
    }

    // 6. x64: the exe's x87 control word export reads this module's software word
#if defined(_M_X64)
    typedef unsigned short (__cdecl *ControlWordFunction)();
    const ControlWordFunction word = reinterpret_cast<ControlWordFunction>(reinterpret_cast<void *>(GetProcAddress(self, SWG_RECON_X87_CONTROL_WORD_EXPORT)));
    if (word)
    {
        const unsigned short previous = X87::controlWord();
        const unsigned short words[] = { 0x027f, 0x007f, 0x037f, 0x0b7f, 0x0e3f, 0x1f72, 0xffff };
        for (unsigned short w : words)
        {
            X87::setControlWord(w);
            char b[128];
            std::snprintf(b, sizeof(b), "Recon_GetX87ControlWord after setControlWord(0x%04x): 0x%04x, the module's word 0x%04x (expected 0x%04x)", w,
                          word(), X87::controlWord(), X87::normalizeControlWord(w));
            check(word() == X87::normalizeControlWord(w) && word() == X87::controlWord(), b);
        }
        X87::setControlWord(previous);
    }
    // and Recon_SetX87ControlWord loads this module's word (what the x64 plugin calls where x86 Direct3D 9 loads the hardware word)
    typedef void (__cdecl *SetControlWordFunction)(unsigned short);
    const SetControlWordFunction setWord =
        reinterpret_cast<SetControlWordFunction>(reinterpret_cast<void *>(GetProcAddress(self, SWG_RECON_SET_X87_CONTROL_WORD_EXPORT)));
    if (setWord)
    {
        const unsigned short previous = X87::controlWord();
        const unsigned short words[] = { 0x007f, 0x107f, 0x027f, 0x0b7f, 0x0e72 };
        for (unsigned short w : words)
        {
            X87::setControlWord(0x037f);
            setWord(w);
            char b[128];
            std::snprintf(b, sizeof(b), "Recon_SetX87ControlWord(0x%04x): the module's word 0x%04x (expected 0x%04x)", w, X87::controlWord(),
                          X87::normalizeControlWord(w));
            check(X87::controlWord() == X87::normalizeControlWord(w), b);
        }
        X87::setControlWord(previous);
    }
#endif

    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    std::printf(g_failures ? "RESULT FAIL\n" : "RESULT PASS\n");
    return g_failures ? 1 : 0;
}
