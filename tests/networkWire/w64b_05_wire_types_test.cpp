// w64b_05_wire_types_test.cpp -- the compile-time and source-level guards of the network rule
// "no 64-bit Archive overloads, every ambiguity resolved with the 32-bit wire type, never by widening".
//
//   1. widths      Archive::put of every arithmetic type the messages use writes the same number of bytes on x86 and x64 (LLP64: long stays 32 bits),
//                  and the two types whose width follows the architecture (size_t, ptrdiff_t, pointers' integers) are reported, never used.
//   2. overloads   Archive.h declares exactly the put / get overload set the x86 build has (a new overload, e.g. for a 64-bit type, fails here).
//   3. sources     no message class member (AutoVariable<T>, AutoArray<T>) has an architecture dependent type; no Archive::put is called with an
//                  unconverted .size() / sizeof (the narrowing static_cast<uint32_t> / int32_t of the existing code is the rule).
// Exit 0 = pass.  The source directory is given as the first argument (ctest passes src/shared/network).
#include "Archive.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0, g_checks = 0;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("  CHECK FAILED: %s\n", what.c_str());
        }
    }

    template <class T>
    size_t putWidth()
    {
        Archive::ByteStream s;
        Archive::put(s, T());
        return s.getSize();
    }

    void testWidths()
    {
        std::printf("[widths]\n");
        check(putWidth<bool>() == 1, "bool is 1 byte");
        check(putWidth<char>() == 1 && putWidth<signed char>() == 1 && putWidth<unsigned char>() == 1, "char types are 1 byte");
        check(putWidth<short>() == 2 && putWidth<unsigned short>() == 2, "short is 2 bytes");
        check(putWidth<int>() == 4 && putWidth<unsigned int>() == 4, "int is 4 bytes");
        check(putWidth<long>() == 4 && putWidth<unsigned long>() == 4, "long is 4 bytes (LLP64: it stays 32 bits on x64)");
        check(putWidth<float>() == 4, "float is 4 bytes");
        check(putWidth<double>() == 8, "double is 8 bytes");
        check(putWidth<long long>() == 8 && putWidth<unsigned long long>() == 8, "long long is 8 bytes");
        check(putWidth<int8_t>() == 1 && putWidth<uint8_t>() == 1 && putWidth<int16_t>() == 2 && putWidth<uint16_t>() == 2 && putWidth<int32_t>() == 4 &&
                  putWidth<uint32_t>() == 4 && putWidth<int64_t>() == 8 && putWidth<uint64_t>() == 8,
              "the fixed width integer types keep their width");
        check(putWidth<char16_t>() == 2, "Unicode code unit is 2 bytes");
        // the two that follow the architecture: reported, and the sources scan below proves no message member uses them
        std::printf("  info: Archive::put(size_t) writes %zu bytes, Archive::put(ptrdiff_t) writes %zu bytes on this build "
                    "(4 on x86, 8 on x64: the generic arithmetic template accepts them silently, so the scan below is the guard)\n",
                    putWidth<size_t>(), putWidth<std::ptrdiff_t>());
    }

    std::string slurp(const std::filesystem::path &p)
    {
        std::ifstream f(p, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    size_t countOf(const std::string &text, const std::string &needle)
    {
        size_t n = 0;
        for (size_t pos = text.find(needle); pos != std::string::npos; pos = text.find(needle, pos + needle.size()))
            ++n;
        return n;
    }

    void testOverloads(const std::filesystem::path &root)
    {
        std::printf("[overloads]\n");
        const std::string archive = slurp(root / "archive" / "Archive.h");
        check(!archive.empty(), "Archive.h readable");
        // the overload set of the x86 build: put / get of arithmetic (template), std::string, std::u16string, std::pair (template), ByteStream
        check(countOf(archive, "inline void put(ByteStream &target") == 4, "Archive.h declares exactly 4 put overloads (string, u16string, ByteStream and the pair template)");
        check(countOf(archive, "inline void get(ReadIterator &source") == 4, "Archive.h declares exactly 4 get overloads (string, u16string, ByteStream and the pair template)");
        check(countOf(archive, "std::enable_if<std::is_arithmetic<T>::value>::type put(") == 1, "one arithmetic put template");
        check(countOf(archive, "std::enable_if<std::is_arithmetic<T>::value>::type get(") == 1, "one arithmetic get template");
        {
            // no declaration of an overload names a 64-bit type or size_t (the bodies may use size_t for byte counts)
            std::istringstream in(archive);
            std::string line;
            bool bad = false;
            while (std::getline(in, line))
                if ((line.find("put(ByteStream") != std::string::npos || line.find("get(ReadIterator") != std::string::npos) &&
                    (line.find("64") != std::string::npos || line.find("long long") != std::string::npos || line.find("size_t") != std::string::npos))
                    bad = true;
            check(!bad, "no Archive::put / get declaration names a 64-bit type or size_t");
        }
    }

    bool isComment(const std::string &line)
    {
        const size_t i = line.find_first_not_of(" \t");
        return i != std::string::npos && line.compare(i, 2, "//") == 0;
    }

    void testSources(const std::filesystem::path &root)
    {
        std::printf("[sources]\n");
        static const char *const forbiddenTypes[] = {"size_t", "ptrdiff_t", "intptr_t", "uintptr_t", "time_t", "DWORD_PTR", "wchar_t", "long long", "unsigned long",
                                                     "std::size_t", "SIZE_T", "LONG_PTR", "ULONG_PTR", "long double", "int *", "void *"};
        int files = 0, members = 0, puts = 0;
        for (const auto &e : std::filesystem::recursive_directory_iterator(root))
        {
            if (!e.is_regular_file())
                continue;
            const std::string ext = e.path().extension().string();
            if (ext != ".h" && ext != ".cpp" && ext != ".inc")
                continue;
            ++files;
            std::istringstream in(slurp(e.path()));
            std::string line;
            int lineNo = 0;
            while (std::getline(in, line))
            {
                ++lineNo;
                if (isComment(line))
                    continue;
                const std::string code = line.substr(0, line.find("//"));
                for (const char *kind : {"AutoVariable<", "AutoArray<"})
                {
                    size_t pos = 0;
                    while ((pos = code.find(kind, pos)) != std::string::npos)
                    {
                        const size_t open = pos + std::strlen(kind);
                        int depth = 1;
                        size_t k = open;
                        for (; k < code.size() && depth; ++k)
                            depth += (code[k] == '<') - (code[k] == '>');
                        const std::string arg = code.substr(open, k - open - 1);
                        pos = open;
                        if (arg == "T")
                            continue;   // the template's own definition
                        ++members;
                        for (const char *bad : forbiddenTypes)
                            check(arg.find(bad) == std::string::npos, e.path().filename().string() + ":" + std::to_string(lineNo) + " wire member type '" + arg + "' depends on the architecture");
                    }
                }
                const size_t p = code.find("Archive::put(");
                if (p != std::string::npos)
                {
                    ++puts;
                    const bool raw = (code.find(".size()") != std::string::npos || code.find("sizeof") != std::string::npos || code.find("size_t") != std::string::npos) &&
                                     code.find("static_cast<") == std::string::npos;
                    check(!raw, e.path().filename().string() + ":" + std::to_string(lineNo) + " Archive::put of an unconverted size: " + code);
                }
            }
        }
        std::printf("  scanned %d files, %d wire member declarations, %d Archive::put calls\n", files, members, puts);
        check(files > 40 && members > 300, "the scan found the message sources");
    }
}

int main(int argc, char **argv)
{
    testWidths();
    if (argc < 2)
    {
        std::printf("w64b_05_wire_types_test: no source directory given\n");
        return 2;
    }
    const std::filesystem::path root = argv[1];
    testOverloads(root);
    testSources(root);
    std::printf("\nw64b_05_wire_types_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
