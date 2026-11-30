// image_unit_test.cpp -- behaviour tests of the sharedImage library (Image, TargaFormat, ImageFormatList, ImageManipulation,
// SetupSharedImage).  Expectations are derived from the behaviour of the original and checked independently of the
// implementation: synthetic Targa files are built by the test and mipmaps are recomputed with a per-pixel reference formula.
#include "ConfigFile.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "AbstractFile.h"
#include "Image.h"
#include "MemoryBlockManager.h"
#include "SetupSharedFile.h"
#include "PerThreadData.h"
#include "ImageFormatList.h"
#include "ImageManipulation.h"
#include "Report.h"
#include "SetupSharedImage.h"
#include "TargaFormat.h"
#include "TreeFile.h"
#include "TestHarness.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

static std::string g_log;
static void logCallback(char const *text) { g_log += text; }

namespace
{
    struct EmptyConfig : SharedFileConfig::Source
    {
        int getKeyInt(const char *, const char *, int, int d) const { return d; }
        bool getKeyBool(const char *, const char *, int, bool d) const { return d; }
        const char *getKeyString(const char *, const char *, int, const char *) const { return 0; }
    };
    uint32_t g_seed = 12345;
    uint32_t rnd() { g_seed = g_seed * 1664525u + 1013904223u; return g_seed >> 8; }

    std::vector<uint8_t> makeHeader(int idLen, int cmType, int type, int cmStart, int cmLen, int cmDepth, int w, int h, int depth, int desc)
    {
        std::vector<uint8_t> v(18 + static_cast<size_t>(idLen), 0);
        v[0] = static_cast<uint8_t>(idLen);
        v[1] = static_cast<uint8_t>(cmType);
        v[2] = static_cast<uint8_t>(type);
        v[3] = static_cast<uint8_t>(cmStart); v[4] = static_cast<uint8_t>(cmStart >> 8);
        v[5] = static_cast<uint8_t>(cmLen); v[6] = static_cast<uint8_t>(cmLen >> 8);
        v[7] = static_cast<uint8_t>(cmDepth);
        v[12] = static_cast<uint8_t>(w); v[13] = static_cast<uint8_t>(w >> 8);
        v[14] = static_cast<uint8_t>(h); v[15] = static_cast<uint8_t>(h >> 8);
        v[16] = static_cast<uint8_t>(depth);
        v[17] = static_cast<uint8_t>(desc);
        return v;
    }

    bool loadBuf(const std::vector<uint8_t> &b, Image **img)
    {
        *img = 0;
        return TargaFormat::loadFromBuffer(b.data(), static_cast<int>(b.size()), img);
    }
}

static void testLayoutAndFormats()
{
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK_EQ(sizeof(Image), 0x38u);
#endif
    struct Case { unsigned r, g, b, a; int bpp; Image::PixelFormat f; };
    const Case cases[] = {
        { 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000, 32, Image::PF_bgra_8888 },
        { 0x00ff0000, 0x0000ff00, 0x000000ff, 0x00000000, 24, Image::PF_bgr_888 },
        { 0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff, 32, Image::PF_abgr_8888 },
        { 0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000, 32, Image::PF_rgba_8888 },
        { 0x000000ff, 0x0000ff00, 0x00ff0000, 0x00000000, 24, Image::PF_rgb_888 },
        { 0x0000ff00, 0x00ff0000, 0xff000000, 0x000000ff, 32, Image::PF_argb_8888 },
        { 0, 0, 0, 0, 8, Image::PF_w_8 },
        { 0, 0, 0, 0, 16, Image::PF_nonStandard },
        { 0xf800, 0x07e0, 0x001f, 0, 16, Image::PF_nonStandard },                 // 565: channels are not 8 bits wide
        { 0x00ff0000, 0x0000ff00, 0x000000ff, 0x0000ff00, 32, Image::PF_nonStandard },   // overlapping alpha: no shift ordering matches
        { 0x000000ff, 0x00ff0000, 0x0000ff00, 0, 24, Image::PF_nonStandard },     // r < b < g
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        const Case &c = cases[i];
        Image img(0, 0, 1, 1, c.bpp, c.bpp / 8, c.bpp / 8, c.r, c.g, c.b, c.a);
        CHECK_EQ(static_cast<int>(img.getPixelFormat()), static_cast<int>(c.f));
    }
}

static void testLocking()
{
    FoundationDebug::setThrowOnFatal(true);
    Image img;
    img.setDimensions(4, 3, 24, 3);
    CHECK_EQ(img.getStride(), 12);
    CHECK_EQ(img.getBufferSize(), 36);
    uint8_t *p = img.lock();
    CHECK(p != 0);
    bool threw = false;
    try { img.lock(); } catch (const FatalException &e) { threw = std::strstr(e.what(), "already locked") != 0; }
    CHECK(threw);
    threw = false;
    try { img.setDimensions(1, 1, 8, 1); } catch (const FatalException &e) { threw = std::strstr(e.what(), "image is locked") != 0; }
    CHECK(threw);
    // optional lock on a locked image logs and returns the buffer
    g_log.clear();
    CHECK(img.lock(true) == p);
    CHECK(g_log.find("tried to lock() already locked image") != std::string::npos);
    img.unlock();
    threw = false;
    try { img.unlock(); } catch (const FatalException &e) { threw = std::strstr(e.what(), "image not locked") != 0; }
    CHECK(threw);
    img.setReadOnly();
    threw = false;
    try { img.lock(); } catch (const FatalException &e) { threw = std::strstr(e.what(), "read-only") != 0; }
    CHECK(threw);
    g_log.clear();
    CHECK(img.lock(true) == 0);
    CHECK(g_log.find("tried to lock() read-only image") != std::string::npos);
    CHECK(img.lockReadOnly() == p);
    img.unlock();
    // negative stride keeps a positive size
    Image neg;
    neg.setDimensions(2, 5, 8, 1, -7);
    CHECK_EQ(neg.getBufferSize(), 35);
    FoundationDebug::setThrowOnFatal(false);
}

static void testTarga()
{
    // ---- type 2, 24 bit: 3x2, rows stored bottom-up in the file
    {
        std::vector<uint8_t> f = makeHeader(2, 0, 2, 0, 0, 0, 3, 2, 24, 0);
        f[18] = 'x'; f[19] = 'y';
        for (int i = 0; i < 18; ++i)
            f.push_back(static_cast<uint8_t>(i + 1));
        Image *img;
        CHECK(loadBuf(f, &img));
        CHECK(img != 0);
        if (img)
        {
            CHECK_EQ(img->getWidth(), 3);
            CHECK_EQ(img->getHeight(), 2);
            CHECK_EQ(img->getBitsPerPixel(), 24);
            CHECK_EQ(img->getBytesPerPixel(), 3);
            CHECK_EQ(img->getStride(), 9);
            CHECK_EQ(img->getRedMask(), 0xff0000u);
            CHECK_EQ(img->getGreenMask(), 0xff00u);
            CHECK_EQ(img->getBlueMask(), 0xffu);
            CHECK_EQ(img->getAlphaMask(), 0u);
            CHECK_EQ(static_cast<int>(img->getPixelFormat()), static_cast<int>(Image::PF_bgr_888));
            const uint8_t *px = img->lockReadOnly();
            // file row 1 (the last 9 bytes: 10..18) is the image's first row
            for (int i = 0; i < 9; ++i)
                CHECK_EQ(px[i], static_cast<uint8_t>(10 + i));
            for (int i = 0; i < 9; ++i)
                CHECK_EQ(px[9 + i], static_cast<uint8_t>(1 + i));
            img->unlock();
            delete img;
        }
    }
    // ---- type 2, 32 bit with 8 alpha bits, then the alpha rules
    {
        std::vector<uint8_t> f = makeHeader(0, 0, 2, 0, 0, 0, 2, 1, 32, 8);
        for (int i = 0; i < 8; ++i)
            f.push_back(static_cast<uint8_t>(200 + i));
        Image *img;
        CHECK(loadBuf(f, &img));
        if (img)
        {
            CHECK_EQ(img->getAlphaMask(), 0xff000000u);
            CHECK_EQ(static_cast<int>(img->getPixelFormat()), static_cast<int>(Image::PF_bgra_8888));
            delete img;
        }
        f[17] = 0;   // 32 bit without alpha bits
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK(img == 0);
        CHECK_EQ(g_log, std::string("TargaFormat does not support 32 bit images with alpha bit depth 0 (should  be 8)\n"));
        f = makeHeader(0, 0, 2, 0, 0, 0, 1, 1, 24, 8);
        f.resize(30, 0);
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("TargaFormat does not support alpha bit depth 8 on non-32-bit formats\n"));
        f = makeHeader(0, 0, 2, 0, 0, 0, 1, 1, 16, 0);
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("Targa type 2 does not support image with pixel bit depth 16\n"));
    }
    // ---- type 2 with a colour map in the file: the pixel data starts after the map
    {
        std::vector<uint8_t> f = makeHeader(0, 1, 2, 0, 5, 24, 1, 1, 24, 0);
        for (int i = 0; i < 15; ++i) f.push_back(0xEE);
        f.push_back(7); f.push_back(8); f.push_back(9);
        Image *img;
        CHECK(loadBuf(f, &img));
        if (img)
        {
            const uint8_t *px = img->lockReadOnly();
            CHECK(px[0] == 7 && px[1] == 8 && px[2] == 9);
            img->unlock();
            delete img;
        }
    }
    // ---- type 3 grey
    {
        std::vector<uint8_t> f = makeHeader(1, 0, 3, 0, 0, 0, 2, 2, 8, 0);
        const uint8_t data[4] = { 1, 2, 3, 4 };
        f.insert(f.end(), data, data + 4);
        Image *img;
        CHECK(loadBuf(f, &img));
        if (img)
        {
            CHECK_EQ(static_cast<int>(img->getPixelFormat()), static_cast<int>(Image::PF_w_8));
            const uint8_t *px = img->lockReadOnly();
            CHECK(px[0] == 3 && px[1] == 4 && px[2] == 1 && px[3] == 2);
            img->unlock();
            delete img;
        }
        f = makeHeader(0, 1, 3, 0, 0, 0, 1, 1, 8, 0);
        f.resize(40);
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("Targa type 3 must have targaHeader->m_colorMapType == 0 (currently == 8)\n"));   // the original prints the pixel depth
    }
    // ---- type 1: 8-bit indices, 256 x 24 bit palette; the image is the FIRST byte of each palette entry
    {
        std::vector<uint8_t> f = makeHeader(0, 1, 1, 0, 256, 24, 3, 2, 8, 0);
        for (int i = 0; i < 256; ++i) { f.push_back(static_cast<uint8_t>(255 - i)); f.push_back(1); f.push_back(2); }
        const uint8_t idx[6] = { 0, 1, 2, 10, 20, 30 };
        f.insert(f.end(), idx, idx + 6);
        Image *img;
        CHECK(loadBuf(f, &img));
        if (img)
        {
            CHECK_EQ(img->getBitsPerPixel(), 8);
            const uint8_t *px = img->lockReadOnly();
            const uint8_t expect[6] = { 245, 235, 225, 255, 254, 253 };
            for (int i = 0; i < 6; ++i)
                CHECK_EQ(px[i], expect[i]);
            img->unlock();
            delete img;
        }
        g_log.clear();
        f[5] = 255; f[6] = 0;   // colour map length 255
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("Targa type 1 must have targaHeader->m_colorMapLength == 256 (currently == 255)\n"));
    }
    // ---- header level rules and messages
    {
        Image *img;
        std::vector<uint8_t> tiny(10, 0);
        g_log.clear();
        CHECK(!loadBuf(tiny, &img));
        CHECK_EQ(g_log, std::string("buffer cannot be a targa, smaller than header size\n"));
        std::vector<uint8_t> f = makeHeader(0, 0, 2, 0, 0, 0, 1, 1, 24, 0x20);
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("TargaFormat only supports lower left origin, currently (upper left)\n"));
        f[17] = 0x10;
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("TargaFormat only supports lower left origin, currently (lower right)\n"));
        f[17] = 0;
        f[8] = 5;
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("TargaFormat does not support non-zero x or y origin offset (5 0)\n"));
        f[8] = 0;
        const int types[] = { 0, 9, 10, 11, 0x20, 0x21, 4 };
        const char *msg[] = { "Targa type 0 not supported yet.\n", "Targa type 9 not supported yet.\n", "Targa type 10 not supported yet.\n",
                              "Targa type 11 not supported yet.\n", "Targa type 32 not supported yet.\n", "Targa type 33not supported yet.\n",
                              "TargaFormat does not support image type 4\n" };
        for (int i = 0; i < 7; ++i)
        {
            f[2] = static_cast<uint8_t>(types[i]);
            g_log.clear();
            CHECK(!loadBuf(f, &img));
            CHECK_EQ(g_log, std::string(msg[i]));
        }
        // truncated pixel data is refused (deliberate hardening, the original reads past the buffer)
        f = makeHeader(0, 0, 2, 0, 0, 0, 4, 4, 24, 0);
        f.resize(18 + 10);
        g_log.clear();
        CHECK(!loadBuf(f, &img));
        CHECK_EQ(g_log, std::string("TargaFormat: truncated pixel data\n"));
    }
    // ---- the ImageFormat interface
    {
        TargaFormat t;
        CHECK_STR(t.getName(), "Targa");
        CHECK_EQ(t.getCommonExtensionCount(), 1);
        CHECK_STR(t.getCommonExtension(0), "tga");
        CHECK(!t.isValidImage("anything.tga"));
        g_log.clear();
        CHECK(!t.isValidImage(""));
        CHECK_EQ(g_log, std::string("TargaFormat::isValidImage(): bad filename\n"));
        Image *img = reinterpret_cast<Image *>(1);
        g_log.clear();
        CHECK(!t.loadImage("", &img));
        CHECK_EQ(g_log, std::string("TargaFormat::loadImage(): bad filename\n"));
        g_log.clear();
        CHECK(!t.loadImage("x.tga", 0));
        CHECK_EQ(g_log, std::string("TargaFormat::loadImage(): null image pointer\n"));
    }
}

// ---- mipmap reference: per-pixel, per-channel formula written without the library's templates
static void fillRandom(Image &img)
{
    uint8_t *p = img.lock();
    for (int i = 0; i < img.getBufferSize(); ++i)
        p[i] = static_cast<uint8_t>(rnd());
    img.unlock();
}

static void setFormat(Image &img, Image::PixelFormat f, int w, int h)
{
    int bytes = 4;
    unsigned r = 0, g = 0, b = 0, a = 0;
    switch (f)
    {
    case Image::PF_bgra_8888: r = 0xff0000; g = 0xff00; b = 0xff; a = 0xff000000; break;
    case Image::PF_bgr_888:   r = 0xff0000; g = 0xff00; b = 0xff; bytes = 3; break;
    case Image::PF_abgr_8888: r = 0xff000000u; g = 0xff0000; b = 0xff00; a = 0xff; break;
    case Image::PF_rgba_8888: r = 0xff; g = 0xff00; b = 0xff0000; a = 0xff000000; break;
    case Image::PF_rgb_888:   r = 0xff; g = 0xff00; b = 0xff0000; bytes = 3; break;
    case Image::PF_argb_8888: r = 0xff00; g = 0xff0000; b = 0xff000000u; a = 0xff; break;
    default: break;
    }
    img.setDimensions(w, h, bytes * 8, bytes);
    img.setPixelInformation(r, g, b, a);
}

static void testMipmaps()
{
    FoundationDebug::setThrowOnFatal(true);
    ImageManipulation::install(ImageManipulation::Data());
    const Image::PixelFormat formats[] = { Image::PF_bgra_8888, Image::PF_bgr_888, Image::PF_abgr_8888, Image::PF_rgba_8888, Image::PF_rgb_888, Image::PF_argb_8888 };
    int compared = 0;
    for (size_t fi = 0; fi < sizeof(formats) / sizeof(formats[0]); ++fi)
    {
        for (int mode = 0; mode < 3; ++mode)
            for (int trial = 0; trial < 6; ++trial)
            {
                const int sw = 2 + static_cast<int>(rnd() % 13);
                const int sh = 2 + static_cast<int>(rnd() % 13);
                const int dw = (mode == 1) ? sw : sw / 2;
                const int dh = (mode == 2) ? sh : sh / 2;
                Image src, dst;
                setFormat(src, formats[fi], sw, sh);
                setFormat(dst, formats[fi], dw, dh);
                fillRandom(src);
                ImageManipulation::mipmap(src, dst);
                const int n = src.getBytesPerPixel();
                const uint8_t *s = src.lockReadOnly();
                const uint8_t *d = dst.lockReadOnly();
                bool same = true;
                for (int y = 0; y < dh; ++y)
                    for (int x = 0; x < dw; ++x)
                        for (int c = 0; c < n; ++c)
                        {
                            unsigned expect = 0;
                            if (mode == 0)
                                for (int dy = 0; dy < 2; ++dy)
                                    for (int dx = 0; dx < 2; ++dx)
                                        expect += s[(2 * y + dy) * src.getStride() + (2 * x + dx) * n + c] >> 2;
                            else if (mode == 1)
                                for (int dy = 0; dy < 2; ++dy)
                                    expect += s[(2 * y + dy) * src.getStride() + x * n + c] >> 1;
                            else
                                for (int dx = 0; dx < 2; ++dx)
                                    expect += s[y * src.getStride() + (2 * x + dx) * n + c] >> 1;
                            if (d[y * dst.getStride() + x * n + c] != expect)
                                same = false;
                        }
                src.unlock();
                dst.unlock();
                CHECK(same);
                ++compared;
            }
    }
    // wrong relations and unsupported formats are fatal
    {
        Image src, dst;
        setFormat(src, Image::PF_bgra_8888, 8, 8);
        setFormat(dst, Image::PF_bgra_8888, 3, 4);
        bool threw = false;
        try { ImageManipulation::mipmap(src, dst); } catch (const FatalException &e) { threw = std::strstr(e.what(), "Unexpected error: mipmap generation failing [source w=8,h=8], [dest w=3,h=4].") != 0; }
        CHECK(threw);
        Image w1, w2;
        w1.setDimensions(4, 4, 8, 1); w1.setPixelInformation(0, 0, 0, 0);
        w2.setDimensions(2, 2, 8, 1); w2.setPixelInformation(0, 0, 0, 0);
        threw = false;
        try { ImageManipulation::mipmap(w1, w2); } catch (const FatalException &e) { threw = std::strstr(e.what(), "unsupported format for conversion") != 0; }
        CHECK(threw);
    }
    std::printf("mipmaps compared: %d\n", compared);
    FoundationDebug::setThrowOnFatal(false);
}

static void testFormatList()
{
    TreeFile::addSearchPath(".", 1);
    ConfigFile config;
    config.loadString("[SharedImage]\n\tsample=1\n", ".");
    SetupSharedImage::install(&config, SetupSharedImage::Data());
    CHECK(SetupSharedImage::isInstalled());
    CHECK(SetupSharedImage::getSample());
    CHECK(ImageFormatList::isInstalled());
    CHECK(ImageManipulation::isInstalled());
    CHECK_EQ(ImageFormatList::getImageFormatCount(), 1);
    CHECK_STR(ImageFormatList::getImageFormat(0)->getName(), "Targa");
    // unknown extension / missing file: no image, no crash
    g_log.clear();
    CHECK(ImageFormatList::loadImage("nosuchfile.tga", false) == 0);
    CHECK(g_log.find("failed to open file [nosuchfile.tga]") != std::string::npos);
    CHECK(ImageFormatList::loadImage("file.unknown", false) == 0);

    // a Targa written to disk and loaded through TreeFile + the extension map (upper-case extension)
    {
        std::vector<uint8_t> f = makeHeader(0, 0, 3, 0, 0, 0, 2, 1, 8, 0);
        f.push_back(9); f.push_back(8);
        std::string path = "image_unit_test_tmp.TGA";
        FILE *fp = std::fopen(path.c_str(), "wb");
        CHECK(fp != 0);
        if (fp)
        {
            std::fwrite(f.data(), 1, f.size(), fp);
            std::fclose(fp);
            Image *img = ImageFormatList::loadImage("image_unit_test_tmp.TGA", true);
            CHECK(img != 0);
            if (img)
            {
                CHECK(img->isReadOnly());
                const uint8_t *px = img->lockReadOnly();
                CHECK(px[0] == 9 && px[1] == 8);
                img->unlock();
                delete img;
            }
            Image *byIndex = ImageFormatList::loadImage("image_unit_test_tmp.TGA", 0, false);
            CHECK(byIndex != 0);
            CHECK(byIndex && !byIndex->isReadOnly());
            delete byIndex;
            std::remove(path.c_str());
        }
    }

    SetupSharedImage::remove();
    CHECK(!SetupSharedImage::isInstalled());
    CHECK_EQ(ImageFormatList::getImageFormatCount(), 0);
    ImageFormatList::remove();
    CHECK(!ImageFormatList::isInstalled());
    ImageManipulation::remove();
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    {
        EmptyConfig cfg;
        SharedFileConfig::setSource(&cfg);
        SetupSharedFile::install(false, 0);
        SharedFileConfig::setSource(0);
    }
    Report::bindLogCallback(&logCallback);
    std::printf("layout"); std::printf("%c", 10); testLayoutAndFormats();
    std::printf("locking"); std::printf("%c", 10); testLocking();
    std::printf("targa"); std::printf("%c", 10); testTarga();
    std::printf("mipmaps"); std::printf("%c", 10); testMipmaps();
    std::printf("formatlist"); std::printf("%c", 10); testFormatList();
    ExitChain::run();
    std::printf("image_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
