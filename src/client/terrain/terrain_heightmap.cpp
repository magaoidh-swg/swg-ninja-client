// terrain_heightmap -- render / query the procedural terrain height of a planet from the client install.
//   terrain_heightmap --planet naboo --center 0,0 --size 2048 --res 512 [--out out/terrain] [--client DIR] [--range min,max]
//   terrain_heightmap --planet naboo --query -4800,4150            (print height + flags)
//   terrain_heightmap --planet naboo --points pts.txt   (add --mesh to use the 8-triangle tile surface instead of the exact generator)
//   terrain_heightmap --planet naboo --trace x,z               (layer-by-layer evaluation trace)
//   terrain_heightmap --planet naboo --tree [depth]            (layer tree dump)
//   [old]                                                                    (lines "x z" -> "x z height flags" on stdout)
// Writes <out>/<planet>_<cx>_<cz>_<size>m_<res>.pgm (16-bit PGM) and .png (8-bit grey) and prints min/max and the number of
// samples that touched an unimplemented input (HeightFlags).
#include "ClientInstall.h"
#include "Terrain.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif

using namespace swg::terrain;

static void mkdirs(const std::string &path)
{
    std::string cur;
    for (size_t i = 0; i <= path.size(); ++i)
    {
        if (i == path.size() || path[i] == '/' || path[i] == '\\')
        {
            if (!cur.empty() && cur.back() != ':') MKDIR(cur.c_str());
        }
        if (i < path.size()) cur += path[i];
    }
}

static uint32_t crcTable[256];
static uint32_t crc32(const uint8_t *d, size_t n, uint32_t crc = 0)
{
    if (!crcTable[1])
        for (uint32_t i = 0; i < 256; ++i)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            crcTable[i] = c;
        }
    crc = ~crc;
    for (size_t i = 0; i < n; ++i)
        crc = crcTable[(crc ^ d[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}
static void be32(std::vector<uint8_t> &v, uint32_t x)
{
    v.push_back((uint8_t)(x >> 24));
    v.push_back((uint8_t)(x >> 16));
    v.push_back((uint8_t)(x >> 8));
    v.push_back((uint8_t)x);
}
static void pngChunk(std::vector<uint8_t> &out, const char *type, const std::vector<uint8_t> &data)
{
    be32(out, (uint32_t)data.size());
    std::vector<uint8_t> td(type, type + 4);
    td.insert(td.end(), data.begin(), data.end());
    out.insert(out.end(), td.begin(), td.end());
    be32(out, crc32(td.data(), td.size()));
}
// 8-bit greyscale PNG using stored (uncompressed) deflate blocks: no zlib dependency needed.
static bool writePng(const std::string &path, int w, int h, const std::vector<uint8_t> &grey)
{
    std::vector<uint8_t> raw;
    for (int y = 0; y < h; ++y)
    {
        raw.push_back(0);
        raw.insert(raw.end(), grey.begin() + (size_t)y * w, grey.begin() + (size_t)(y + 1) * w);
    }
    std::vector<uint8_t> z;
    z.push_back(0x78);
    z.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size() || raw.empty())
    {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        const bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back((uint8_t)(n & 0xff));
        z.push_back((uint8_t)(n >> 8));
        z.push_back((uint8_t)(~n & 0xff));
        z.push_back((uint8_t)((~n >> 8) & 0xff));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
        if (last)
            break;
    }
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw)
    {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    be32(z, (b << 16) | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    std::vector<uint8_t> ihdr;
    be32(ihdr, w);
    be32(ihdr, h);
    ihdr.push_back(8);
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    pngChunk(png, "IHDR", ihdr);
    pngChunk(png, "IDAT", z);
    pngChunk(png, "IEND", {});
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    std::fwrite(png.data(), 1, png.size(), f);
    std::fclose(f);
    return true;
}


static const char *opName(int op)
{
    static const char *n[] = {"replace", "add", "subtract", "multiply"};
    return (op >= 0 && op < 4) ? n[op] : "?";
}
static void dumpLayer(const Layer &l, int depth, int maxDepth, const Terrain &t)
{
    const std::string ind((size_t)depth * 2, ' ');
    std::printf("%sLAYER '%s'%s%s%s%s\n", ind.c_str(), l.hdr.name.c_str(), l.hdr.active ? "" : " [inactive]", l.invertBoundaries ? " invB" : "",
                l.invertFilters ? " invF" : "", l.affectsHeight ? " [height]" : "");
    for (const Boundary &b : l.boundaries)
    {
        std::printf("%s  %s v%u '%s'%s ff=%d fd=%.3f", ind.c_str(), tagToString(b.tag).c_str(), b.version, b.hdr.name.c_str(), b.hdr.active ? "" : " [inactive]", b.featherFunction, b.featherDistance);
        if (b.kind == Boundary::Circle) std::printf(" c=(%.1f,%.1f) r=%.1f", b.cx, b.cz, b.radius);
        else if (b.kind == Boundary::Rectangle) std::printf(" rect=(%.1f,%.1f)-(%.1f,%.1f)", b.rect.x0, b.rect.z0, b.rect.x1, b.rect.z1);
        else std::printf(" %zu pts extent=(%.1f,%.1f)-(%.1f,%.1f) width=%.1f", b.points.size(), b.rect.x0, b.rect.z0, b.rect.x1, b.rect.z1, b.width);
        if (b.localWaterTable) std::printf(" WATER h=%.2f", b.waterHeight);
        std::printf("\n");
    }
    for (const Filter &f : l.filters)
        std::printf("%s  %s v%u '%s'%s ff=%d fd=%.3f low=%.3f high=%.3f fam=%d scaleY=%.3f\n", ind.c_str(), tagToString(f.tag).c_str(), f.version, f.hdr.name.c_str(), f.hdr.active ? "" : " [inactive]", f.featherFunction, f.featherDistance, f.low, f.high, f.familyId, f.scaleY);
    for (const Affector &a : l.affectors)
    {
        std::printf("%s  %s v%u '%s'%s", ind.c_str(), tagToString(a.tag).c_str(), a.version, a.hdr.name.c_str(), a.hdr.active ? "" : " [inactive]");
        if (a.kind == Affector::HeightConstant) std::printf(" op=%s height=%.3f", opName(a.operation), a.height);
        else if (a.kind == Affector::HeightFractal) std::printf(" op=%s scaleY=%.3f fam=%d", opName(a.operation), a.height, a.familyId);
        else if (a.kind == Affector::HeightTerrace) std::printf(" step=%.3f fraction=%.3f", a.height, a.fraction);
        else if (a.kind == Affector::Road || a.kind == Affector::River) std::printf(" %zu pts width=%.1f hdta=%zu segs", a.points.size(), a.width, a.heightData.segments.size());
        std::printf("\n");
    }
    if (maxDepth >= 0 && depth >= maxDepth)
    {
        if (!l.children.empty())
            std::printf("%s  ... %zu sublayers\n", ind.c_str(), l.children.size());
        return;
    }
    for (auto &c : l.children)
        dumpLayer(*c, depth + 1, maxDepth, t);
}

static bool parsePair(const char *s, double &a, double &b) { return std::sscanf(s, "%lf,%lf", &a, &b) == 2; }

int main(int argc, char **argv)
{
    std::string client = ClientInstall::defaultDir(), planet = "naboo", outDir = "out/terrain", pointsFile;
    double cx = 0, cz = 0, size = 2048, rmin = 0, rmax = 0, qx = 0, qz = 0;
    int res = 512, treeDepth = -1;
    bool useMesh = false, haveRange = false, haveQuery = false, haveTrace = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&]() -> const char * { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--client") client = next();
        else if (a == "--planet") planet = next();
        else if (a == "--center")
        {
            if (!parsePair(next(), cx, cz))
            {
                std::fprintf(stderr, "bad --center\n");
                return 2;
            }
        }
        else if (a == "--size") size = std::atof(next());
        else if (a == "--res") res = std::atoi(next());
        else if (a == "--out") outDir = next();
        else if (a == "--range")
        {
            if (!parsePair(next(), rmin, rmax))
            {
                std::fprintf(stderr, "bad --range\n");
                return 2;
            }
            haveRange = true;
        }
        else if (a == "--query")
        {
            if (!parsePair(next(), qx, qz))
            {
                std::fprintf(stderr, "bad --query\n");
                return 2;
            }
            haveQuery = true;
        }
        else if (a == "--points") pointsFile = next();
        else if (a == "--mesh") useMesh = true;
        else if (a == "--trace")
        {
            if (!parsePair(next(), qx, qz))
            {
                std::fprintf(stderr, "bad --trace\n");
                return 2;
            }
            haveTrace = true;
        }
        else if (a == "--tree") treeDepth = std::atoi(next());
        else
        {
            std::fprintf(stderr, "usage: terrain_heightmap --planet P [--mesh] [--center x,z --size m --res n] [--query x,z] [--points file] [--out dir] [--client dir] [--range min,max]\n");
            return 2;
        }
    }
    ClientInstall inst;
    if (!inst.load(client))
    {
        std::fprintf(stderr, "cannot load client config from %s\n", client.c_str());
        return 1;
    }
    std::vector<uint8_t> data;
    const std::string logical = "terrain/" + planet + ".trn";
    if (!inst.vfs.open(logical, data))
    {
        std::fprintf(stderr, "%s not found in the install\n", logical.c_str());
        return 1;
    }
    Terrain t;
    ParseReport rep;
    if (!t.load(data, rep))
    {
        std::fprintf(stderr, "parse failed: %s\n", rep.errors.empty() ? "?" : rep.errors[0].c_str());
        return 1;
    }
    for (auto &u : rep.unknown)
        std::fprintf(stderr, "warning: %s\n", u.c_str());
    if (t.isSpaceStub())
    {
        std::fprintf(stderr, "%s is a space terrain stub (no ground)\n", logical.c_str());
        return 1;
    }

    if (treeDepth >= 0)
    {
        std::printf("%s: header v%u name '%s' mapWidth %.0f chunk %.0f tiles/chunk %d globalWater %d (%.2f) fractals %zu\n", planet.c_str(), t.header().version, t.header().name.c_str(),
                    t.header().mapWidth, t.header().chunkWidth, t.header().tilesPerChunk, t.header().useGlobalWaterTable, t.header().globalWaterTableHeight, t.fractals().size());
        for (auto &l : t.layers())
            dumpLayer(*l, 0, treeDepth, t);
        return 0;
    }
    if (haveTrace)
    {
        std::fputs(t.traceHeight((float)qx, (float)qz).c_str(), stdout);
        return 0;
    }
    if (haveQuery)
    {
        uint32_t fl = 0;
        const float h = useMesh ? t.getHeightMesh((float)qx, (float)qz, &fl) : t.getHeight((float)qx, (float)qz, &fl);
        float wh = 0;
        const bool hasWater = t.getWaterHeight((float)qx, (float)qz, wh);
        std::printf("%s (%.3f, %.3f): height %.6f flags 0x%x water %s %.3f\n", planet.c_str(), qx, qz, h, fl, hasWater ? "yes" : "no", wh);
        return 0;
    }
    if (!pointsFile.empty())
    {
        FILE *f = std::fopen(pointsFile.c_str(), "r");
        if (!f)
        {
            std::fprintf(stderr, "cannot open %s\n", pointsFile.c_str());
            return 1;
        }
        double x, z;
        while (std::fscanf(f, "%lf %lf", &x, &z) == 2)
        {
            uint32_t fl = 0;
            const float h = useMesh ? t.getHeightMesh((float)x, (float)z, &fl) : t.getHeight((float)x, (float)z, &fl);
            std::printf("%.4f %.4f %.6f %u\n", x, z, h, fl);
        }
        std::fclose(f);
        return 0;
    }

    if (res < 2)
        res = 2;
    std::vector<float> hm((size_t)res * res);
    uint32_t anyFlags = 0;
    size_t flagged = 0;
    float mn = 1e30f, mx = -1e30f;
    const double step = size / (res - 1), x0 = cx - size * 0.5, z0 = cz - size * 0.5;
    for (int j = 0; j < res; ++j)
        for (int i = 0; i < res; ++i)
        {
            uint32_t fl = 0;
            // image row 0 = north-most (largest z) so the picture reads like a map
            const float h = useMesh ? t.getHeightMesh((float)(x0 + i * step), (float)(z0 + (res - 1 - j) * step), &fl) : t.getHeight((float)(x0 + i * step), (float)(z0 + (res - 1 - j) * step), &fl);
            hm[(size_t)j * res + i] = h;
            if (fl)
            {
                ++flagged;
                anyFlags |= fl;
            }
            mn = std::min(mn, h);
            mx = std::max(mx, h);
        }
    const float lo = haveRange ? (float)rmin : mn, hi = haveRange ? (float)rmax : mx;
    std::vector<uint8_t> grey((size_t)res * res);
    std::vector<uint8_t> pgm16;
    for (size_t k = 0; k < hm.size(); ++k)
    {
        float v = hi > lo ? (hm[k] - lo) / (hi - lo) : 0.0f;
        v = v < 0 ? 0 : (v > 1 ? 1 : v);
        grey[k] = (uint8_t)(v * 255.0f + 0.5f);
        const uint16_t w = (uint16_t)(v * 65535.0f + 0.5f);
        pgm16.push_back(w >> 8);
        pgm16.push_back(w & 0xff);
    }
    mkdirs(outDir);
    char base[512];
    std::snprintf(base, sizeof(base), "%s/%s_%d_%d_%dm_%d", outDir.c_str(), planet.c_str(), (int)cx, (int)cz, (int)size, res);
    FILE *f = std::fopen((std::string(base) + ".pgm").c_str(), "wb");
    if (f)
    {
        std::fprintf(f, "P5\n%d %d\n65535\n", res, res);
        std::fwrite(pgm16.data(), 1, pgm16.size(), f);
        std::fclose(f);
    }
    const bool pngOk = writePng(std::string(base) + ".png", res, res, grey);
    std::printf("%s: %dx%d samples over %.0fm centred (%.0f,%.0f), height min %.2f max %.2f m; flagged samples %zu/%zu (flags 0x%x)\n",
                planet.c_str(), res, res, size, cx, cz, mn, mx, flagged, hm.size(), anyFlags);
    std::printf("wrote %s.pgm %s.png%s\n", base, base, pngOk ? "" : " (png failed)");
    return 0;
}
