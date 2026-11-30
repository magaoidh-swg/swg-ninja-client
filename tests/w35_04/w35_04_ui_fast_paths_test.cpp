// w35_04_ui_fast_paths_test.cpp -- the UI parts of [ClientImprovements] smoothPlay against their v1.0 paths in one process.
//
//   1. UIUtils::SetFastConversions (src/client/ui/UIUtils.cpp): FormatFloat / FormatLong / FormatPoint / FormatColor and ParseFloat / ParseLong / ParsePoint /
//      ParseColor answer exactly what the v1.0 conversions answer -- the text, the value, the return value, and for a failed parse the untouched output -- for the
//      special values (zeros, NaN, infinities, denormals, the half-up rounding cases of the 2005 CRT's "%0.2f"), random bit patterns, random "nice" values, the
//      texts the formats wrote and malformed texts, the first time (a miss) and again (a hit), with keys that share a slot of the table.  The time of a load of
//      repeated values (hits) and of distinct values (misses) with and without it is printed.
//   2. UIBaseObject::SetFastPropertyNames (src/client/ui/UIBaseObject.cpp): GetPropertyNames (for a copy and not) and GetLinkPropertyNames give the same lists,
//      and the UI's own operations built on them -- CopyPropertiesFrom through DuplicateObject, Link -- leave every widget with the same properties, for
//      pages, buttons, texts, text boxes, images, check boxes, composites and progress bars carrying random properties (children included).  The time of
//      duplicating and linking such a page with and without both parts is printed.
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIProgressbar.h"
#include "UIString.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"
#include "UIWidget.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            if (s_failures <= 40)
                std::printf("FAIL: %s\n", what.c_str());
        }
    }

    double nowMs()
    {
        static LARGE_INTEGER frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
    }

    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    float floatFromBits(uint32_t bits) { float f = 0.0f; std::memcpy(&f, &bits, sizeof(f)); return f; }
    uint32_t bitsOf(float f) { uint32_t b = 0; std::memcpy(&b, &f, sizeof(b)); return b; }

    // ---- 1. the conversions -------------------------------------------------------------------------------------------------------------------------------------
    template <class Format> void compareFormat(const char *what, Format format, int &count)
    {
        UIUtils::SetFastConversions(false);
        UIString v1;
        const bool okV1 = format(v1);
        UIUtils::SetFastConversions(true);
        UIString miss, hit;
        const bool okMiss = format(miss);
        const bool okHit = format(hit);
        UIUtils::SetFastConversions(false);
        ++count;
        if (okV1 != okMiss || okV1 != okHit || v1 != miss || v1 != hit)
            check(false, std::string(what) + ": '" + N(v1) + "' v1.0, '" + N(miss) + "' / '" + N(hit) + "' remembered");
    }

    // a parse of `text` into a value that starts as `sentinel`: the result and the value after it
    template <class T, class Parse> void compareParse(const char *what, const UIString &text, const T &sentinel, Parse parse, bool (*same)(const T &, const T &), int &count)
    {
        UIUtils::SetFastConversions(false);
        T v1 = sentinel;
        const bool okV1 = parse(text, v1);
        UIUtils::SetFastConversions(true);
        T miss = sentinel, hit = sentinel;
        const bool okMiss = parse(text, miss);
        const bool okHit = parse(text, hit);
        UIUtils::SetFastConversions(false);
        ++count;
        if (okV1 != okMiss || okV1 != okHit || !same(v1, miss) || !same(v1, hit))
            check(false, std::string(what) + " of '" + N(text) + "' differs from the v1.0 parse");
    }

    bool sameFloat(const float &a, const float &b) { return bitsOf(a) == bitsOf(b); }
    bool sameLong(const long &a, const long &b) { return a == b; }
    bool samePoint(const UIPoint &a, const UIPoint &b) { return a.x == b.x && a.y == b.y; }
    bool sameColor(const UIColor &a, const UIColor &b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

    void testConversions()
    {
        std::printf("1. the conversions remembered (UIUtils::SetFastConversions) against the v1.0 conversions\n");
        std::mt19937 random(35041u);
        std::vector<float> floats = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 0.25f, 0.4f, 2.0f, 2.125f, 2.135f, 0.005f, 0.015f, -0.001f, 0.995f, 9.995f, 99.995f, 1e30f, -1e30f,
                                      1e-30f, std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(),
                                      std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest(), 0.003921568859368563f,
                                      16777216.0f, 123456.789f };
        for (int i = 0; i < 20000; ++i)
            floats.push_back(floatFromBits(static_cast<uint32_t>(random())));
        for (int i = 0; i < 20000; ++i)
            floats.push_back(static_cast<float>(static_cast<int>(random() % 200001) - 100000) / 100.0f);
        for (int i = 0; i < 5000; ++i)
            floats.push_back(static_cast<float>(static_cast<int>(random() % 2001) - 1000) / 8.0f);   // exact binary halves: the half-up cases
        int formats = 0, parses = 0;
        std::vector<UIString> texts;
        for (size_t i = 0; i < floats.size(); ++i)
        {
            const float f = floats[i];
            compareFormat("FormatFloat", [f](UIString &out) { return UIUtils::FormatFloat(out, f); }, formats);
            UIString text;
            UIUtils::FormatFloat(text, f);
            if (i % 4 == 0)
                texts.push_back(text);
        }
        std::vector<long> longs = { 0, 1, -1, 7, 100, -100, 2147483647L, -2147483647L - 1L, 65535, -65536 };
        for (int i = 0; i < 20000; ++i)
            longs.push_back(static_cast<long>(static_cast<int32_t>(random())));
        for (size_t i = 0; i < longs.size(); ++i)
        {
            const long l = longs[i];
            compareFormat("FormatLong", [l](UIString &out) { return UIUtils::FormatLong(out, l); }, formats);
            UIString text;
            UIUtils::FormatLong(text, l);
            if (i % 4 == 0)
                texts.push_back(text);
        }
        for (int i = 0; i < 20000; ++i)
        {
            const UIPoint p(static_cast<UIScalar>(static_cast<int32_t>(random()) >> (random() % 31)), static_cast<UIScalar>(static_cast<int32_t>(random()) >> (random() % 31)));
            compareFormat("FormatPoint", [&p](UIString &out) { return UIUtils::FormatPoint(out, p); }, formats);
            UIColor c;
            c.r = static_cast<unsigned char>(random());
            c.g = static_cast<unsigned char>(random());
            c.b = static_cast<unsigned char>(random());
            c.a = static_cast<unsigned char>(random());
            compareFormat("FormatColor", [&c](UIString &out) { return UIUtils::FormatColor(out, c); }, formats);
            if (i % 8 == 0)
            {
                UIString text;
                UIUtils::FormatPoint(text, p);
                texts.push_back(text);
                UIUtils::FormatColor(text, c);
                texts.push_back(text);
            }
        }
        // malformed and unusual texts (each parse fails or succeeds the same way)
        const char *const odd[] = { "", " ", "-", "--1", "+1", "1.2.3", ".", "-.5", "5.", "abc", "1e5", "12,", ",5", "1,2,3", " 12 , 34 ", "#12345", "#1234567", "#GGHHII",
                                    " #ffffff ", "#ffffff ", "#FfFfFf", "#00000000", "\t42", "42\t", "0x10", "2147483648", "-2147483649", "99999999999999999999", "1,2",
                                    "-0", "-0.00", "0.001", "true", "false", "#", "#ff", "123456789012345678901234567890.5" };
        for (size_t i = 0; i < sizeof(odd) / sizeof(odd[0]); ++i)
            texts.push_back(W(odd[i]));
        UIString wide = W("12");
        wide.push_back(static_cast<UIChar>(0x0661));                      // an Arabic-Indic digit: not a digit of the parsers
        texts.push_back(wide);
        for (size_t i = 0; i < texts.size(); ++i)
        {
            const float floatSentinel = 777.25f;
            compareParse<float>("ParseFloat", texts[i], floatSentinel, [](const UIString &s, float &v) { return UIUtils::ParseFloat(s, v); }, &sameFloat, parses);
            compareParse<long>("ParseLong", texts[i], -12345L, [](const UIString &s, long &v) { return UIUtils::ParseLong(s, v); }, &sameLong, parses);
            compareParse<UIPoint>("ParsePoint", texts[i], UIPoint(-7, 9), [](const UIString &s, UIPoint &v) { return UIUtils::ParsePoint(s, v); }, &samePoint, parses);
            UIColor colorSentinel;
            colorSentinel.r = 1; colorSentinel.g = 2; colorSentinel.b = 3; colorSentinel.a = 4;
            compareParse<UIColor>("ParseColor", texts[i], colorSentinel, [](const UIString &s, UIColor &v) { return UIUtils::ParseColor(s, v); }, &sameColor, parses);
        }
        // the narrow overload goes through the wide one
        {
            UIUtils::SetFastConversions(false);
            UINarrowString a;
            UIUtils::FormatFloat(a, 0.4f);
            UIUtils::SetFastConversions(true);
            UINarrowString b, c;
            UIUtils::FormatFloat(b, 0.4f);
            UIUtils::FormatFloat(c, 0.4f);
            UIUtils::SetFastConversions(false);
            check(a == b && a == c && a == "0.40", "the narrow FormatFloat of 0.4: '" + a + "' / '" + b + "' / '" + c + "'");
        }
        std::printf("   %d formats and %d parses compared (each: the v1.0 answer, the first remembered answer, the second)\n", formats, parses);

        // the time: a load of the few values a UI copies over and over (hits), and of values never seen twice (misses)
        const int kCalls = 200000;
        double ms[2][2] = { { 0, 0 }, { 0, 0 } };
        for (int fast = 0; fast < 2; ++fast)
        {
            UIUtils::SetFastConversions(fast != 0);
            UIString out;
            float parsed = 0.0f;
            double t0 = nowMs();
            for (int i = 0; i < kCalls; ++i)
            {
                UIUtils::FormatFloat(out, floats[static_cast<size_t>(i % 8)]);
                UIUtils::ParseFloat(out, parsed);
            }
            ms[fast][0] = nowMs() - t0;
            t0 = nowMs();
            for (int i = 0; i < kCalls; ++i)
            {
                UIUtils::FormatFloat(out, static_cast<float>(i) * 0.37f + static_cast<float>(fast) * 1.0e6f);
                UIUtils::ParseFloat(out, parsed);
            }
            ms[fast][1] = nowMs() - t0;
        }
        UIUtils::SetFastConversions(false);
        std::printf("   %d FormatFloat + ParseFloat pairs: repeated values %.1f ms (v1.0) -> %.1f ms (remembered, %.1f x); distinct values %.1f ms -> %.1f ms (%.2f x)\n",
                    kCalls, ms[0][0], ms[1][0], ms[1][0] > 0.0 ? ms[0][0] / ms[1][0] : 0.0, ms[0][1], ms[1][1], ms[1][1] > 0.0 ? ms[0][1] / ms[1][1] : 0.0);
        check(ms[1][0] < ms[0][0], "remembered conversions of repeated values are faster than the v1.0 ones");
    }

    // ---- 2. the property name lists and what is built on them --------------------------------------------------------------------------------------------------
    std::string dump(const UIBaseObject &object, int depth = 0)
    {
        std::string text;
        text += std::string(static_cast<size_t>(depth) * 2, ' ') + object.GetTypeName() + " '" + object.GetName() + "'\n";
        UIBaseObject::UIPropertyNameVector names;
        object.GetPropertyNames(names, false);
        for (size_t i = 0; i < names.size(); ++i)
        {
            UIString value;
            const bool ok = object.GetProperty(names[i], value);
            text += std::string(static_cast<size_t>(depth) * 2 + 2, ' ') + names[i].get() + (ok ? "=" : " (none)=") + N(value) + "\n";
        }
        UIBaseObject::UIObjectList children;
        object.GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            text += dump(**i, depth + 1);
        return text;
    }

    std::string names(const UIBaseObject &object, int kind)
    {
        UIBaseObject::UIPropertyNameVector list;
        if (kind == 0)
            object.GetPropertyNames(list, false);
        else if (kind == 1)
            object.GetPropertyNames(list, true);
        else
            object.GetLinkPropertyNames(list);
        std::string text;
        for (size_t i = 0; i < list.size(); ++i)
            text += list[i].get() + ";";
        return text;
    }

    UIWidget *makeWidget(int kind)
    {
        switch (kind % 8)
        {
        case 0: return new UIPage;
        case 1: return new UIButton;
        case 2: return new UIText;
        case 3: return new UITextbox;
        case 4: return new UIImage;
        case 5: return new UICheckbox;
        case 6: return new UIComposite;
        default: return new UIProgressbar;
        }
    }

    // random properties on `widget` (its own property names, values of every shape the UI writes), the same for a given seed
    void randomProperties(UIWidget &widget, std::mt19937 &random)
    {
        static const char *const values[] = { "true", "false", "0", "1", "-5", "17", "12,34", "0,0", "640,480", "0.25", "1.5", "0.40", "-0.5", "#102030", "#ffffff",
                                              "#AABBCCDD", "", "garbage", "/styles.none", "3,4,5,6", "10", "Horizontal", "Vertical", "@ui:test", "w35 text" };
        UIBaseObject::UIPropertyNameVector list;
        widget.GetPropertyNames(list, false);
        for (size_t i = 0; i < list.size(); ++i)
            if (random() % 3 == 0)
                widget.SetProperty(list[i], W(values[random() % (sizeof(values) / sizeof(values[0]))]));
        // a few properties of the property map (names no class knows)
        for (int i = 0; i < 4; ++i)
        {
            char name[32];
            std::snprintf(name, sizeof(name), "W35Custom%u", static_cast<unsigned>(random() % 12));
            widget.SetProperty(UILowerString(name), W(values[random() % (sizeof(values) / sizeof(values[0]))]));
        }
    }

    UIPage *buildPage(uint32_t seed)
    {
        std::mt19937 random(seed);
        UIPage *const page = new UIPage;
        page->SetName("w35page");
        page->Attach(nullptr);
        randomProperties(*page, random);
        for (int i = 0; i < 12; ++i)
        {
            UIWidget *const child = makeWidget(static_cast<int>(random() % 8));
            char name[24];
            std::snprintf(name, sizeof(name), "child%d", i);
            child->SetName(name);
            randomProperties(*child, random);
            page->AddChild(child);
        }
        return page;
    }

    struct Results
    {
        std::string names;
        std::string duplicate;
        std::string linked;
    };

    Results run(uint32_t seed)
    {
        Results r;
        UIPage *const page = buildPage(seed);
        r.names = names(*page, 0) + "|" + names(*page, 1) + "|" + names(*page, 2);
        UIBaseObject::UIObjectList children;
        page->GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            r.names += "|" + names(**i, 0) + "|" + names(**i, 1) + "|" + names(**i, 2);
        UIBaseObject *const copy = page->DuplicateObject();
        r.duplicate = copy ? dump(*copy) : std::string("(none)");
        if (copy)
        {
            copy->Attach(nullptr);
            copy->Link();
            r.linked = dump(*copy);
            copy->Detach(nullptr);
        }
        page->Link();
        r.linked += dump(*page);
        page->Detach(nullptr);
        return r;
    }

    void testPropertyNames()
    {
        std::printf("2. the property name lists remembered (UIBaseObject::SetFastPropertyNames) with the conversions, against the v1.0 path\n");
        int pages = 0;
        for (uint32_t seed = 1; seed <= 60; ++seed)
        {
            UIBaseObject::SetFastPropertyNames(false);
            UIUtils::SetFastConversions(false);
            const Results v1 = run(seed);
            UIBaseObject::SetFastPropertyNames(true);
            UIUtils::SetFastConversions(true);
            const Results fast = run(seed);
            const Results again = run(seed);   // the remembered lists and answers of the first fast run
            UIBaseObject::SetFastPropertyNames(false);
            UIUtils::SetFastConversions(false);
            char what[64];
            std::snprintf(what, sizeof(what), "page of seed %u", seed);
            check(v1.names == fast.names && v1.names == again.names, std::string(what) + ": the property name lists");
            check(v1.duplicate == fast.duplicate && v1.duplicate == again.duplicate, std::string(what) + ": the duplicate's properties");
            check(v1.linked == fast.linked && v1.linked == again.linked, std::string(what) + ": the properties after Link");
            check(v1.duplicate.size() > 1000, std::string(what) + ": the duplicate has properties");
            ++pages;
        }
        std::printf("   %d pages of 13 widgets of 8 classes with random properties: the same lists, duplicates and linked properties\n", pages);

        // the time: duplicating and linking such a page (the work of an icon viewer's creation in the datapad's first opening).  The two paths alternate, three
        // passes each, and the fastest pass of each path is compared: a single pass of the shared machine's load does not decide the check
        const int kRounds = 300;
        const int kPasses = 3;
        double ms[2] = { 0.0, 0.0 };
        for (int pass = 0; pass < kPasses; ++pass)
            for (int fast = 0; fast < 2; ++fast)
            {
                UIBaseObject::SetFastPropertyNames(fast != 0);
                UIUtils::SetFastConversions(fast != 0);
                UIPage *const page = buildPage(7u);
                const double t0 = nowMs();
                for (int i = 0; i < kRounds; ++i)
                {
                    UIBaseObject *const copy = page->DuplicateObject();
                    copy->Attach(nullptr);
                    copy->Link();
                    copy->Detach(nullptr);
                }
                const double elapsed = nowMs() - t0;
                if (pass == 0 || elapsed < ms[fast])
                    ms[fast] = elapsed;
                page->Detach(nullptr);
            }
        UIBaseObject::SetFastPropertyNames(false);
        UIUtils::SetFastConversions(false);
        std::printf("   %d duplicates + links of a page of 13 widgets (the best of %d alternating passes): %.1f ms (v1.0) -> %.1f ms (fast paths, %.2f x)\n", kRounds, kPasses,
                    ms[0], ms[1], ms[1] > 0.0 ? ms[0] / ms[1] : 0.0);
        check(ms[1] < ms[0], "duplicating and linking with the fast paths is faster than the v1.0 path");
    }
}

int main()
{
    std::printf("w35_04_ui_fast_paths_test: the UI parts of [ClientImprovements] smoothPlay against their v1.0 paths\n");
    testConversions();
    testPropertyNames();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    if (s_failures)
    {
        std::printf("FAILED\n");
        return 1;
    }
    std::printf("PASS\n");
    return 0;
}
