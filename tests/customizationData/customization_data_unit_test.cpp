// customization_data_unit_test.cpp -- behavioural tests of CustomizationData, the variable family and CustomizationDataProperty.
// Expected values are derived by hand from the behaviour of the original, NOT from running the code under test.
#include "CustomizationTestSupport.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "Colors.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PaletteArgb.h"
#include "PaletteColorCustomizationVariable.h"
#include "PerThreadData.h"
#include "TestHarness.h"
#include "Transform.h"

#include <cctype>
#include <string>
#include <vector>

namespace
{
    int g_modCount = 0;
    void modCallback(const CustomizationData &, const void *context) { g_modCount += context ? *static_cast<const int *>(context) : 1; }

    typedef std::vector<std::pair<std::string, int> > Dump;
    void dumpCallback(const std::string &path, const CustomizationVariable *v, void *context)
    {
        Dump *d = static_cast<Dump *>(context);
        d->push_back(std::make_pair(path, static_cast<const RangedIntCustomizationVariable *>(v)->getValue()));
    }
    Dump dump(const CustomizationData &cd, bool remote)
    {
        Dump d;
        cd.iterateOverConstVariables(dumpCallback, &d, remote);
        return d;
    }
    BasicRangedIntCustomizationVariable *basic(CustomizationData &cd, const char *path)
    {
        return static_cast<BasicRangedIntCustomizationVariable *>(cd.findVariable(path));
    }

    void testByteCountRule()
    {
        struct Case { int lo, hi, expect; };
        const Case cases[] = { { 0, 256, 1 }, { 0, 257, 2 }, { -1, 10, 2 }, { 254, 256, 1 }, { 255, 256, 2 }, { 0, 1, 1 }, { 0, 0, 2 }, { 10, 5, 1 }, { 0, 1000, 2 } };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            BasicRangedIntCustomizationVariable v(cases[i].lo, cases[i].lo, cases[i].hi);
            CHECK_EQ(v.getPersistedDataByteCount(), cases[i].expect);
            CHECK(v.doesVariablePersist());
        }
    }

    void testVariableValues()
    {
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();
        cd->addVariableTakeOwnership("/shared_owner/blend1", new BasicRangedIntCustomizationVariable(0, 3, 10));
        cd->addVariableTakeOwnership("/shared_owner/blend2", new BasicRangedIntCustomizationVariable(0, 0, 10));
        BasicRangedIntCustomizationVariable *a = basic(*cd, "/shared_owner/blend1");
        BasicRangedIntCustomizationVariable *b = basic(*cd, "/SHARED_owner/BLEND2");
        CHECK(a && b && a != b);
        CHECK_EQ(a->getValue(), 3);
        CHECK(a->getOwner() == cd);

        g_modCount = 0;
        cd->registerModificationListener(modCallback, nullptr);
        a->setValue(7);
        CHECK_EQ(a->getValue(), 7);
        CHECK_EQ(g_modCount, 1);
        a->setValue(10);   // out of range: unchanged, no signal
        a->setValue(-1);
        CHECK_EQ(a->getValue(), 7);
        CHECK_EQ(g_modCount, 1);

        // dependent variable: the dependent receives every setValue, even a rejected one
        a->setDependentVariable("/shared_owner/blend2");
        CHECK(b->getIsDependentVariable() && !a->getIsDependentVariable());
        a->setValue(4);
        CHECK_EQ(b->getValue(), 4);
        a->setValue(99);   // rejected by a, forwarded to b (rejected there too)
        CHECK_EQ(a->getValue(), 4);
        CHECK_EQ(b->getValue(), 4);
        b->setValue(1);
        CHECK_EQ(a->getValue(), 4);

        // normalised float accessors
        CHECK_EQ(a->getRangeSize(), 10);
        a->setNormalizedFloatValue(0.5f);
        CHECK_EQ(a->getValue(), 5);
        a->setNormalizedFloatValue(2.0f);   // min(0 + trunc(10 * 2), 9)
        CHECK_EQ(a->getValue(), 9);
        a->setNormalizedFloatValue(-0.5f);  // -5 -> rejected by the range check, value stays
        CHECK_EQ(a->getValue(), 9);
        CHECK(a->getNormalizedFloatValue() == 0.9f);   // 9 / 10 with the fdiv rounded to float (retail x87 precision 24 bit)
        // 10 * 0.7f = 6.99999988...; the retail client's 24 bit fmul rounds it to 7.0 before __ftol (6 at 53 bit precision)
        a->setNormalizedFloatValue(0.7f);
        CHECK_EQ(a->getValue(), 7);
        BasicRangedIntCustomizationVariable degenerate(5, 5, 5);
        CHECK(degenerate.getNormalizedFloatValue() == 0.0f);

        cd->deregisterModificationListener(modCallback, nullptr);
        cd->release();
    }

    void testPersistenceFormat()
    {
        CdTest::loadCustomizationIdManager();
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();
        cd->addVariableTakeOwnership("/shared_owner/blend1", new BasicRangedIntCustomizationVariable(0, 3, 10));          // id 1, one byte
        cd->addVariableTakeOwnership("/private/index_color_1", new BasicRangedIntCustomizationVariable(-5, -2, 1000));    // id 5, two bytes
        cd->addVariableTakeOwnership("/shared_owner/age", new BasicRangedIntCustomizationVariable(0, 255, 256));          // id 19, one byte (255)
        CustomizationData::ByteVector bytes;
        cd->saveToByteVector(bytes);
        // iteration order is directory-map order: variables of the root first (none), then sub directories ordered by CRC of their names
        CHECK_EQ(bytes.size(), static_cast<size_t>(2 + (1 + 1) + (1 + 2) + (1 + 1)));
        CHECK_EQ(bytes[0], 1);
        CHECK_EQ(bytes[1], 3);
        // find each id's record regardless of directory order
        int found = 0;
        for (size_t i = 2; i < bytes.size();)
        {
            const int id = bytes[i] & 0x7f;
            const bool wide = (bytes[i] & 0x80) != 0;
            if (id == 1) { CHECK(!wide && bytes[i + 1] == 3); ++found; }
            if (id == 5) { CHECK(wide && bytes[i + 1] == 0xfe && bytes[i + 2] == 0xff); ++found; }   // -2 as little endian int16
            if (id == 19) { CHECK(!wide && bytes[i + 1] == 255); ++found; }
            i += wide ? 3 : 2;
        }
        CHECK_EQ(found, 3);

        // restore into a fresh object
        Object owner2;
        CustomizationData *cd2 = new CustomizationData(owner2);
        cd2->fetch();
        cd2->addVariableTakeOwnership("/shared_owner/blend1", new BasicRangedIntCustomizationVariable(0, 0, 10));
        cd2->addVariableTakeOwnership("/private/index_color_1", new BasicRangedIntCustomizationVariable(-5, 0, 1000));
        cd2->addVariableTakeOwnership("/shared_owner/age", new BasicRangedIntCustomizationVariable(0, 0, 256));
        cd2->registerModificationListener(modCallback, nullptr);
        g_modCount = 0;
        CHECK(cd2->restoreFromByteVector(bytes));
        CHECK(g_modCount >= 1);
        CHECK_EQ(basic(*cd2, "/shared_owner/blend1")->getValue(), 3);
        CHECK_EQ(basic(*cd2, "/private/index_color_1")->getValue(), -2);
        CHECK_EQ(basic(*cd2, "/shared_owner/age")->getValue(), 255);

        // string form: raw bytes with 00 -> ff 01, ff -> ff 02, terminated by ff 03
        const std::string s = cd->writeLocalDataToString();
        CHECK(s.size() >= 2 && static_cast<unsigned char>(s[s.size() - 2]) == 0xff && s[s.size() - 1] == 3);
        CHECK(s.find('\0') == std::string::npos);
        Object owner3;
        CustomizationData *cd3 = new CustomizationData(owner3);
        cd3->fetch();
        cd3->addVariableTakeOwnership("/shared_owner/blend1", new BasicRangedIntCustomizationVariable(0, 0, 10));
        cd3->addVariableTakeOwnership("/private/index_color_1", new BasicRangedIntCustomizationVariable(-5, 0, 1000));
        cd3->addVariableTakeOwnership("/shared_owner/age", new BasicRangedIntCustomizationVariable(0, 0, 256));
        cd3->loadLocalDataFromString(s);
        CHECK(dump(*cd3, true) == dump(*cd, true));

        // zero-valued bytes need escaping: blend1 = 0 -> record "01 00"
        basic(*cd, "/shared_owner/blend1")->setValue(0);
        basic(*cd, "/shared_owner/age")->setValue(255);
        const std::string s2 = cd->writeLocalDataToString();
        CHECK(s2.find(std::string("\xff\x01", 2)) != std::string::npos);
        CHECK(s2.find(std::string("\xff\x02", 2)) != std::string::npos);
        cd3->loadLocalDataFromString(s2);
        CHECK(dump(*cd3, true) == dump(*cd, true));

        // corrupt inputs
        CdTest::recordedWarnings().clear();
        CHECK(!cd3->restoreFromByteVector(CustomizationData::ByteVector()));
        CustomizationData::ByteVector v2;
        v2.push_back(2); v2.push_back(0);
        CHECK(!cd3->restoreFromByteVector(v2));
        CustomizationData::ByteVector v3;
        v3.push_back(1);
        CHECK(!cd3->restoreFromByteVector(v3));          // version 1 but only one byte -> corrupt
        CustomizationData::ByteVector v4;
        v4.push_back(1); v4.push_back(5); v4.push_back(1);
        CHECK(!cd3->restoreFromByteVector(v4));          // 5 variables need >= 12 bytes
        CustomizationData::ByteVector v5;
        v5.push_back(1); v5.push_back(1); v5.push_back(100); v5.push_back(0);
        CHECK(!cd3->restoreFromByteVector(v5));          // id 100 is not mapped
        CustomizationData::ByteVector v6;
        v6.push_back(1); v6.push_back(1); v6.push_back(17); v6.push_back(7);   // id 17 ("/b/c") is mapped but undeclared -> warning, skipped, result true
        CHECK(cd3->restoreFromByteVector(v6));
        CHECK_EQ(CdTest::recordedWarnings().size(), static_cast<size_t>(6));
        CHECK(CdTest::recordedWarnings()[0].find("zero-length customization data") != std::string::npos);
        CHECK(CdTest::recordedWarnings()[1].find("unsupported version [2]") != std::string::npos);
        CHECK(CdTest::recordedWarnings()[5].find("undeclared variable [b/c]") != std::string::npos);

        // string escapes
        CdTest::recordedWarnings().clear();
        cd3->loadLocalDataFromString(std::string("\x01\xff", 2));                 // ends in the middle of an escape
        cd3->loadLocalDataFromString(std::string("\x01\xff\x09", 3));             // unsupported escape
        CHECK_EQ(CdTest::recordedWarnings().size(), static_cast<size_t>(2));
        CHECK(CdTest::recordedWarnings()[0].find("unexpected end of data") != std::string::npos);
        CHECK(CdTest::recordedWarnings()[1].find("unsupported escape character ord=[9]") != std::string::npos);

        cd3->release();
        cd2->release();
        cd->release();
    }

    void testDirectoriesAndMounting()
    {
        CdTest::loadCustomizationIdManager();
        Object ownerA, ownerB;
        CustomizationData *a = new CustomizationData(ownerA);
        CustomizationData *b = new CustomizationData(ownerB);
        a->fetch();
        b->fetch();
        a->addVariableTakeOwnership("/private/index_color_1", new BasicRangedIntCustomizationVariable(0, 1, 10));
        a->addVariableTakeOwnership("a", new BasicRangedIntCustomizationVariable(0, 2, 10));       // no leading slash = root
        b->addVariableTakeOwnership("/shared_owner/blend1", new BasicRangedIntCustomizationVariable(0, 6, 10));
        b->addVariableTakeOwnership("/shared_owner/wide/deep/leaf_a", new BasicRangedIntCustomizationVariable(0, 8, 10));

        CHECK(a->findConstVariable("/PRIVATE/Index_Color_1") != nullptr);
        CHECK(a->findConstVariable("/a") != nullptr && a->findConstVariable("/a") == a->findConstVariable("a"));
        CHECK(a->findConstVariable("/nope/none") == nullptr);
        CHECK(a->findConstVariable("") == nullptr);

        // replacing a variable deletes the old one and keeps the slot
        CdTest::recordedWarnings().clear();
        a->addVariableTakeOwnership("/private/index_color_1", new BasicRangedIntCustomizationVariable(0, 9, 10));
        CHECK_EQ(basic(*a, "/private/index_color_1")->getValue(), 9);
        CHECK_EQ(CdTest::recordedWarnings().size(), static_cast<size_t>(1));
        a->addVariableTakeOwnership("/x", nullptr);
        CHECK_EQ(CdTest::recordedWarnings().size(), static_cast<size_t>(2));

        a->registerModificationListener(modCallback, nullptr);
        g_modCount = 0;
        CHECK(a->mountRemoteCustomizationData(*b, "/shared_owner", "/shared_owner"));
        CHECK_EQ(g_modCount, 1);
        const Dump withRemote = dump(*a, true);
        const Dump withoutRemote = dump(*a, false);
        CHECK_EQ(withoutRemote.size(), static_cast<size_t>(2));
        CHECK_EQ(withRemote.size(), static_cast<size_t>(4));
        CHECK(a->findConstVariable("/shared_owner/blend1") != nullptr);                      // found through the mounted directory
        CHECK(a->findConstVariable("/shared_owner/wide/deep/leaf_a") != nullptr);
        CHECK(a->getDirectoryOwner("/shared_owner/") == b);
        CHECK(a->getDirectoryOwner("/private/") == a);
        CHECK(a->getDirectoryOwner("/private") == nullptr);                                  // no trailing separator

        // changes in the remote data signal the local listeners
        g_modCount = 0;
        basic(*b, "/shared_owner/blend1")->setValue(2);
        CHECK_EQ(g_modCount, 1);

        // mount errors
        CdTest::recordedWarnings().clear();
        CHECK(!a->mountRemoteCustomizationData(*b, "/not_there", "/elsewhere"));
        CHECK(CdTest::recordedWarnings().size() == 1 && CdTest::recordedWarnings()[0].find("designer bug") == 0);
        CHECK(!a->dismountRemoteCustomizationData("/shared_owner/"));
        CHECK(!a->dismountRemoteCustomizationData("/nothing/here"));
        CHECK(!a->dismountRemoteCustomizationData("/private"));                              // exists, local
        CHECK_EQ(CdTest::recordedWarnings().size(), static_cast<size_t>(4));

        // saving skips remote variables unless asked
        CustomizationData::ByteVector localOnly, withRemoteData;
        a->saveToByteVector(localOnly, false);
        a->saveToByteVector(withRemoteData, true);
        CHECK(withRemoteData.size() > localOnly.size());

        CHECK(a->dismountRemoteCustomizationData("/shared_owner"));
        CHECK(dump(*a, true) == withoutRemote);
        CHECK(a->findConstVariable("/shared_owner/blend1") == nullptr);

        // deleting the remote data while it is mounted removes the link
        CHECK(a->mountRemoteCustomizationData(*b, "/shared_owner", "/shared_owner"));
        CHECK_EQ(dump(*a, true).size(), static_cast<size_t>(4));
        b->release();
        CHECK_EQ(dump(*a, true).size(), static_cast<size_t>(2));
        a->release();
    }

    void testPaletteColor()
    {
        std::vector<PackedArgb> colors;
        for (int i = 0; i < 6; ++i)
            colors.push_back(PackedArgb(255, static_cast<uint8_t>(i * 40), static_cast<uint8_t>(255 - i * 40), static_cast<uint8_t>(i * 10)));
        PaletteArgb palette(colors);
        const int baseRefs = palette.getReferenceCount();
        {
            PaletteColorCustomizationVariable *v = new PaletteColorCustomizationVariable(&palette, 3);
            CHECK_EQ(palette.getReferenceCount(), baseRefs + 1);
            CHECK_EQ(v->getValue(), 3);
            int lo = -1, hi = -1;
            v->getRange(lo, hi);
            CHECK(lo == 0 && hi == 6);
            CHECK_EQ(v->getPersistedDataByteCount(), 1);
            v->setValue(5);
            CHECK_EQ(v->getValue(), 5);
            v->setValue(6);
            v->setValue(-1);
            CHECK_EQ(v->getValue(), 5);
            CHECK(v->getValueAsColor().getArgb() == colors[5].getArgb());
            v->setClosestColor(colors[2]);
            CHECK_EQ(v->getValue(), 2);
            const PaletteArgb *p = v->fetchPalette();
            CHECK(p == &palette);
            CHECK_EQ(palette.getReferenceCount(), baseRefs + 2);
            p->release();
            delete v;
            CHECK_EQ(palette.getReferenceCount(), baseRefs);
            PaletteColorCustomizationVariable *bad = new PaletteColorCustomizationVariable(&palette, 99);   // out of range -> last entry
            CHECK_EQ(bad->getValue(), 5);
            delete bad;
            PaletteColorCustomizationVariable *neg = new PaletteColorCustomizationVariable(&palette, -4);
            CHECK_EQ(neg->getValue(), 5);
            delete neg;
        }
    }

    void testProperty()
    {
        CdTest::loadCustomizationIdManager();
        Object owner;
        CustomizationDataProperty *property = new CustomizationDataProperty(owner);
        CHECK_EQ(property->getPropertyId(), 0xde36cb96u);
        CHECK_EQ(CustomizationDataProperty::getClassPropertyId(), 0xde36cb96u);
        CHECK(&property->getOwner() == &owner);
        CustomizationData *cd = property->getCustomizationData();   // through the hooks bound by CustomizationData::install
        CHECK_EQ(cd->getReferenceCount(), 2);   // the property's own reference + this fetch
        CHECK(&cd->getOwnerObject() == &owner);
        const CustomizationDataProperty *cp = property;
        CHECK(cp->getCustomizationData() == cd);
        CHECK_EQ(cd->getReferenceCount(), 3);
        cd->release();
        cd->release();
        delete property;   // drops the last reference
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    Object::install(false);
    BasicRangedIntCustomizationVariable::install();
    PaletteColorCustomizationVariable::install();
    CustomizationData::install();
    FoundationDebug::setReportSink(CdTest::warningSink);
    FoundationDebug::setFatalHook([](const char *) {});

    testByteCountRule();
    std::printf("testByteCountRule done\n");
    testVariableValues();
    std::printf("testVariableValues done\n");
    testPersistenceFormat();
    std::printf("testPersistenceFormat done\n");
    testDirectoriesAndMounting();
    std::printf("testDirectoriesAndMounting done\n");
    testPaletteColor();
    std::printf("testPaletteColor done\n");
    testProperty();
    std::printf("testProperty done\n");
    std::printf("customization_data_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
