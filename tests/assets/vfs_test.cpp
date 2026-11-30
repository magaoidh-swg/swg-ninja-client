// vfs_test -- startup semantics of ConfigFile + TreeFile on a synthetic client directory that the test builds in a
// temporary directory (no game installation is touched).
#include "InstallVfs.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
static int g_fail = 0, g_pass = 0;
#define CHECK(c, ...) do { if (c) ++g_pass; else { ++g_fail; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void put32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += (char)((v >> (8 * i)) & 0xFF); }

struct F { std::string name, data; bool tomb; };

// Minimal uncompressed version-0005 TRE (no MD5 block).
static void writeTre(const fs::path &p, const std::vector<F> &files)
{
    std::string data, toc, names;
    uint32_t off = 36;
    for (size_t i = 0; i < files.size(); ++i)
    {
        const F &f = files[i];
        put32(toc, 0); put32(toc, (uint32_t)f.data.size());
        put32(toc, f.tomb ? 0 : off); put32(toc, 0); put32(toc, 0); put32(toc, (uint32_t)names.size());
        names += f.name; names += '\0';
        if (!f.tomb) { data += f.data; off += (uint32_t)f.data.size(); }
    }
    std::string h = "EERT"; h += "5000";
    put32(h, (uint32_t)files.size()); put32(h, off); put32(h, 0); put32(h, (uint32_t)toc.size());
    put32(h, 0); put32(h, (uint32_t)names.size()); put32(h, (uint32_t)names.size());
    std::ofstream o(p, std::ios::binary); o << h << data << toc << names;
}

static void writeText(const fs::path &p, const std::string &t)
{
    fs::create_directories(p.parent_path());
    std::ofstream o(p, std::ios::binary); o << t;
}

static std::string readStr(TreeFile &v, const char *n)
{
    std::vector<uint8_t> d;
    if (!v.open(n, d)) return "<none>";
    return std::string(d.begin(), d.end());
}

int main()
{
    fs::path root = fs::temp_directory_path() / "swg_vfs_test_client";
    { std::error_code ec0; fs::remove_all(root, ec0); } fs::create_directories(root);

    writeTre(root / "a.tre",  { {"x/p.txt", "A", false}, {"x/t.txt", "A-t", false}, {"x/tie.txt", "A-tie", false}, {"x/only_a.txt", "oa", false} });
    writeTre(root / "a2.tre", { {"x/tie.txt", "A2-tie", false} });
    writeTre(root / "b.tre",  { {"x/p.txt", "B", false}, {"x/t.txt", "", true} });
    writeTre(root / "c.tre",  { {"x/p.txt", "C-sku1-lowpri", false}, {"x/only_c.txt", "oc", false} });
    // lines deliberately NOT in mount order; includes in file order; key repeated across includes
    writeText(root / "swgemu.cfg", ".include \"first.cfg\"\n.include \"second.cfg\"\n");
    writeText(root / "first.cfg",  "[SharedFile]\n\tsearchTree_01_5=c.tre\n\tsearchTree_00_9=b.tre\n\tsearchTree_00_2=a.tre\n"
                                   "\tsearchTree_00_2=a2.tre\n\tsearchTree_00_7=missing.tre\n[K]\n\tv=first\n");
    writeText(root / "second.cfg", "[K]\n\tv=second\n");

    // ---- config load order + override.cfg absent
    {
        ConfigFile c;
        CHECK(c.loadClientConfig(root.string()), "load swgemu.cfg");
        CHECK(!c.overrideLoaded(), "no override.cfg -> not loaded, silently ignored");
        CHECK(c.missingIncludes().empty(), "no missing includes");
        CHECK(c.getKeyString("K", "v", 0, "") == "second", "later include wins (hypothesis, documented)");
        const std::vector<ConfigFile::Entry> &e = c.entries();
        CHECK(e.size() >= 2 && e[0].sourceFile == "first.cfg" && e[e.size() - 1].sourceFile == "second.cfg", "include order = file order");
        std::vector<ConfigFile::SearchTree> st = c.searchTrees();
        std::string order;
        for (size_t i = 0; i < st.size(); ++i) order += st[i].file + ",";
        CHECK(order == "a.tre,a2.tre,missing.tre,b.tre,c.tre,", "mount order (sku,priority,line): %s", order.c_str());
        ConfigFile none;
        CHECK(!none.loadClientConfig((root / "nodir").string()), "missing main cfg -> false");
    }
    // ---- override.cfg present: read AFTER the includes, so it is last
    writeText(root / "misc" / "override.cfg", "[K]\n\tv=override\n[Extra]\n\te=1\n");
    {
        ConfigFile c;
        CHECK(c.loadClientConfig(root.string()), "load with override");
        CHECK(c.overrideLoaded(), "override.cfg loaded");
        CHECK(c.getKeyString("K", "v", 0, "") == "override", "override.cfg applied last");
        CHECK(c.getKeyInt("Extra", "e", 0, 0) == 1, "override adds keys");
        CHECK(c.entries().back().sourceFile == "override.cfg", "override is the final source");
    }
    fs::remove(root / "misc" / "override.cfg");

    // ---- VFS via InstallVfs (eager mount, silent skip, loose-first)
    InstallVfs *ivp = new InstallVfs; InstallVfs &iv = *ivp;
    CHECK(iv.load(root.string()), "InstallVfs load");
    CHECK(iv.missing.size() == 1 && iv.missing[0] == "missing.tre", "missing archive reported, not fatal");
    CHECK(iv.vfs.archiveCount() == 4, "4 archives mounted (got %zu)", iv.vfs.archiveCount());
    {
        std::string o;
        for (size_t i = 0; i < iv.vfs.mountOrder().size(); ++i) { const std::string &p = iv.vfs.mountOrder()[i]; o += p.substr(p.find_last_of("/\\") + 1) + ","; }
        CHECK(o == "a.tre,a2.tre,b.tre,c.tre,", "eager ascending open order: %s", o.c_str());
    }
    CHECK(readStr(iv.vfs, "x/p.txt") == "B", "highest priority NUMBER wins over higher sku/later mount: got %s", readStr(iv.vfs, "x/p.txt").c_str());
    CHECK(readStr(iv.vfs, "X\\P.TXT") == "B", "case/backslash-insensitive for archives");
    CHECK(readStr(iv.vfs, "x/tie.txt") == "A2-tie", "equal priority: later mounted wins (hypothesis)");
    CHECK(readStr(iv.vfs, "x/only_c.txt") == "oc", "only in sku1");
    CHECK(!iv.vfs.exists("x/t.txt"), "tombstone in higher archive hides lower copy");
    CHECK(!iv.vfs.exists("x/nothing.txt"), "absent");

    // ---- loose files shadow everything (probed first, relative to the client dir)
    writeText(root / "x" / "p.txt", "LOOSE");
    writeText(root / "x" / "t.txt", "LOOSE-t");
    writeText(root / "outside.txt", "NO");
    CHECK(readStr(iv.vfs, "x/p.txt") == "LOOSE", "loose file shadows TRE");
    CHECK(readStr(iv.vfs, "x\\p.txt") == "LOOSE", "backslash path");
    TreeFile::Resolved r;
    CHECK(iv.vfs.resolve("x/p.txt", r) && !r.archive && !r.looseFile.empty(), "resolved as loose");
    CHECK(readStr(iv.vfs, "x/t.txt") == "LOOSE-t", "loose file is not hidden by an archive tombstone");
    CHECK(readStr(iv.vfs, "x/tie.txt") == "A2-tie", "unshadowed names still come from archives");
    CHECK(!iv.vfs.exists("../outside.txt"), "loose probe cannot escape the root");
    CHECK(!iv.vfs.exists("x"), "directory is not a loose file");
    fs::remove(root / "x" / "p.txt");
    CHECK(readStr(iv.vfs, "x/p.txt") == "B", "removing the loose file restores the archive copy");

    delete ivp;   // release archive handles before the directory is removed (Windows)

    // ---- default TreeFile (no loose root) is unchanged
    {
        TreeFile v; std::string e;
        CHECK(v.addSearchTree((root / "a.tre").string(), 2, &e), "addSearchTree");
        writeText(root / "x" / "p.txt", "LOOSE");
        CHECK(readStr(v, "x/p.txt") == "A", "no loose root -> loose files ignored (backward compatible)");
        CHECK(!v.addSearchTree((root / "zzz.tre").string(), 3, &e), "missing archive reports false");
    }

    std::error_code ec; fs::remove_all(root, ec);
    printf("vfs_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
