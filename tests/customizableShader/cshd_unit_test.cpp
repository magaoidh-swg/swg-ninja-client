// cshd_unit_test.cpp -- behaviour tests of CustomizableShaderTemplate ('CSHD') / CustomizableShader on hand-built IFF images.
//
// Expected values come from the file format and from literal numbers chosen here; they are never produced by running the code under test on itself.
#include "CshdTestSupport.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "Colors.h"
#include "CustomizableShader.h"
#include "CustomizableShaderTemplate.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "PerThreadData.h"
#include "RangedIntCustomizationVariable.h"
#include "ShaderEffectList.h"
#include "ShaderImplementationList.h"
#include "ShaderTemplateList.h"
#include "StaticShaderTemplate.h"
#include "Transform.h"
#include "clientGraphics/GraphicsOptionTags.h"

#include <cctype>
#include <cmath>
#include <memory>

using namespace shd;

namespace
{
    using namespace cshdtest;

    // ---- world ------------------------------------------------------------------------------------------------------------------------
    bool paletteExists(const std::string &name) { return gl().files.find(name) != gl().files.end(); }
    bool paletteOpen(const std::string &name, std::vector<uint8_t> &out)
    {
        std::map<std::string, std::vector<uint8_t>>::const_iterator i = gl().files.find(name);
        if (i == gl().files.end()) return false;
        out = i->second;
        return true;
    }

    void freshWorld()
    {
        bindFakeGl(0x200, true);
        GraphicsOptionTags::remove();
        ShaderImplementationList::install();
        ShaderEffectList::install();
        ShaderTemplateList::install();
        StaticShaderTemplate::install(false);
        StaticShader::install();
        CustomizableShaderTemplate::install();
        PaletteArgb::install();
        PaletteArgbList::install();
        PaletteArgb::FileSource source;
        source.exists = paletteExists;
        source.open = paletteOpen;
        PaletteArgb::setFileSource(source);
        gl().files["palette/body.pal"] = paletteFile(bodyPalette);
        gl().files["palette/tf.pal"] = paletteFile(tfPalette);
        gl().files["shader/std.sht"] = standardCshd(1);
        gl().files["shader/old.sht"] = standardCshd(0);
    }
    void teardownWorld(bool strict = true)
    {
        if (strict)
        {
            CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
            CHECK_EQ(ShaderTemplateList::size(), 0);
            CHECK_EQ(gl().staticShadersCreated, gl().staticShadersDestroyed);
        }
        CustomizableShaderTemplate::remove();
        StaticShader::remove();
        StaticShaderTemplate::remove();
        ShaderTemplateList::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
        PaletteArgbList::remove();
    }

    // =================================================================================================================================
    void checkStandardTemplate(const CustomizableShaderTemplate &t)
    {
        typedef CustomizableShaderTemplate T;
        CHECK_EQ(t.getCustomizationVariableCount(), 7);
        CHECK_EQ(t.getIntVariableCount(), 7);
        static const struct { const char *name; bool isPrivate; T::IntVariableKind kind; int lo, def, hi; const char *palette; } expected[] = {
            { "ambient_var", true,  T::IVK_paletteColor, 0, 1, 0, "palette/body.pal" },
            { "diffuse_var", false, T::IVK_paletteColor, 0, 2, 0, "palette/body.pal" },
            { "diffuse_var", true,  T::IVK_paletteColor, 0, 0, 0, "palette/body.pal" },
            { "tex_var",     false, T::IVK_rangedInt,    0, 1, 3, "" },
            { "tex2_var",    true,  T::IVK_rangedInt,    0, 0, 2, "" },
            { "unused_var",  false, T::IVK_rangedInt,    0, 3, 4, "" },
            { "tf_var",      false, T::IVK_paletteColor, 0, 1, 0, "palette/tf.pal" },
        };
        for (int i = 0; i < 7; ++i)
        {
            const T::IntVariableInfo info = t.getIntVariableInfo(i);
            CHECK_STR(info.name, expected[i].name);
            CHECK_STR(t.getCustomizationVariableName(i), expected[i].name);
            CHECK_STR(t.getIntVariableName(i), expected[i].name);
            CHECK_EQ(info.isPrivate, expected[i].isPrivate);
            CHECK_EQ(t.isCustomizationVariablePrivate(i), expected[i].isPrivate);
            CHECK_EQ(t.isIntVariablePrivate(i), expected[i].isPrivate);
            CHECK_EQ(info.kind, expected[i].kind);
            CHECK_EQ(info.defaultValue, expected[i].def);
            if (expected[i].kind == T::IVK_rangedInt)
            {
                CHECK_EQ(info.minValueInclusive, expected[i].lo);
                CHECK_EQ(info.maxValueExclusive, expected[i].hi);
            }
            else
                CHECK_STR(info.palettePathName, expected[i].palette);
        }
        // materials: MT00 with ambient (var 0) + diffuse (var 1); MTUN (not in the shader) with the same ambient var 0 (de-duplicated) + diffuse var 2
        CHECK_EQ(t.getCustomizedMaterialCount(), 2);
        T::MaterialInfo m0 = t.getMaterialInfo(0), m1 = t.getMaterialInfo(1);
        CHECK(m0.materialTag == TAG_STR("MT00") && m0.operations.size() == 2);
        CHECK(m0.operations[0].kind == 'A' && m0.operations[0].variableIndex == 0 && m0.operations[1].kind == 'D' && m0.operations[1].variableIndex == 1);
        CHECK(m1.materialTag == TAG_STR("MTUN") && m1.operations.size() == 2);
        CHECK(m1.operations[0].kind == 'A' && m1.operations[0].variableIndex == 0 && m1.operations[1].kind == 'D' && m1.operations[1].variableIndex == 2);
        // texture selections
        CHECK_EQ(t.getCachedTextureCount(), 5);
        CHECK_STR(t.getCachedTexturePathName(0), "texture/p0.dds");
        CHECK_STR(t.getCachedTexturePathName(4), "texture/q1.dds");
        CHECK_EQ(t.getTextureIntOperationCount(), 3);
        T::TextureOperationInfo o0 = t.getTextureIntOperationInfo(0), o1 = t.getTextureIntOperationInfo(1), o2 = t.getTextureIntOperationInfo(2);
        CHECK(o0.textureTag == TAG_STR("TXA0") && o0.baseTextureIndex == 0 && o0.textureCount == 3 && o0.variableIndex == 3);
        CHECK(o1.textureTag == TAG_STR("TXB0") && o1.baseTextureIndex == 3 && o1.textureCount == 2 && o1.variableIndex == 4);
        CHECK(o2.textureTag == TAG_STR("TXNO") && o2.baseTextureIndex == 0 && o2.textureCount == 4 && o2.variableIndex == 5);
        CHECK_EQ(t.getTextureFactorIntOperationCount(), 1);
        T::TextureFactorOperationInfo f0 = t.getTextureFactorIntOperationInfo(0);
        CHECK(f0.textureFactorTag == TAG_STR("TF00") && f0.variableIndex == 6);
    }

    void testLoad()
    {
        freshWorld();
        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/std.sht");
        const CustomizableShaderTemplate *t = dynamic_cast<const CustomizableShaderTemplate *>(st);
        CHECK(t != nullptr);
        if (t)
        {
            checkStandardTemplate(*t);
            // the base SSHT keeps MT00 / TXA0 / TXB0 / TF00, so the template flags are the base's
            CHECK(dynamic_cast<const StaticShaderTemplate *>(&t->getBaseShaderTemplate()) != nullptr);
            CHECK_EQ(t->isOpaqueSolid(), t->getBaseShaderTemplate().isOpaqueSolid());
            CHECK_EQ(t->isCollidable(), t->getBaseShaderTemplate().isCollidable());
            CHECK_EQ(t->castsShadows(), t->getBaseShaderTemplate().castsShadows());
            CHECK(!t->containsPrecalculatedVertexLighting());       // inherited default
            // 3 palettes' worth of factories hold references: body.pal x 3 variables (0,1,2), tf.pal x 1
            const TemporaryCrcString body("palette/body.pal", true), tf("palette/tf.pal", true);
            PaletteArgb *bp = PaletteArgbList::fetch(body, false);
            PaletteArgb *tp = PaletteArgbList::fetch(tf, false);
            CHECK(bp && tp);
            if (bp && tp)
            {
                CHECK_EQ(bp->getReferenceCount(), 3 + 1);          // three factories + this fetch
                CHECK_EQ(tp->getReferenceCount(), 1 + 1);
                bp->release(); tp->release();
            }
        }
        st->release();
        teardownWorld();
    }

    void testLoadVersion0000()
    {
        freshWorld();
        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/old.sht");
        const CustomizableShaderTemplate *t = dynamic_cast<const CustomizableShaderTemplate *>(st);
        CHECK(t != nullptr);
        if (t)
        {
            typedef CustomizableShaderTemplate T;
            // 0000: no private flag in the records, every variable is private; the TFAC form is skipped
            CHECK_EQ(t->getCustomizationVariableCount(), 3);
            CHECK(t->getIntVariableInfo(0).name == "ambient_var" && t->getIntVariableInfo(0).isPrivate && t->getIntVariableInfo(0).kind == T::IVK_paletteColor);
            CHECK(t->getIntVariableInfo(1).name == "diffuse_var" && t->getIntVariableInfo(1).isPrivate);
            // the texture operation record is the same in 0000, but its private flag byte is still read
            CHECK(t->getIntVariableInfo(2).name == "tex_var" && !t->getIntVariableInfo(2).isPrivate && t->getIntVariableInfo(2).kind == T::IVK_rangedInt);
            CHECK_EQ(t->getIntVariableInfo(2).maxValueExclusive, 3);
            CHECK_EQ(t->getTextureFactorIntOperationCount(), 0);
            CHECK_EQ(t->getCustomizedMaterialCount(), 1);
            CHECK_EQ(t->getCachedTextureCount(), 3);
        }
        st->release();
        teardownWorld();
    }

    void testFailurePaths()
    {
        freshWorld();
        // unsupported version: a Fatal here (the retail code loads nothing and crashes on first use)
        gl().files["shader/v7.sht"] = form("CSHD", { form("0007", { baseSsht() }) });
        bool fatal = false;
        try { ShaderTemplateList::fetch("shader/v7.sht"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        // EMCL: dispatched to the emissive class, whose loader enters 'DFCL' -> chunk mismatch
        gl().files["shader/emcl.sht"] = form("CSHD", { form("0001", { baseSsht(), form("MATR", { entr(TAG_STR("MT00"), { colorOp("EMCL", 1, "e_var", true, "palette/body.pal", 0) }) }) }) });
        fatal = false;
        try { ShaderTemplateList::fetch("shader/emcl.sht"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        // unknown operation chunk
        gl().files["shader/zzzz.sht"] = form("CSHD", { form("0001", { baseSsht(), form("MATR", { entr(TAG_STR("MT00"), { colorOp("ZZZZ", 1, "e_var", true, "palette/body.pal", 0) }) }) }) });
        fatal = false;
        try { ShaderTemplateList::fetch("shader/zzzz.sht"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        // WarningStrictFatal of RangedIntVariableFactory: default outside [min, max) -> Warning (a Fatal when strict)
        gl().files["shader/baddef.sht"] = form("CSHD", { form("0001", { baseSsht(), txtr({ "texture/p0.dds" }, { tx1d(TAG_STR("TXA0"), 0, 1, "bad_var", false, 5) }) }) });
        const int w0 = FoundationDebug::getWarningCount();
        const ShaderTemplate *bad = ShaderTemplateList::fetch("shader/baddef.sht");
        CHECK(bad != nullptr);
        CHECK_EQ(FoundationDebug::getWarningCount(), w0 + 1);
        bad->release();
        FoundationDebug::setStrict(true);
        fatal = false;
        try { ShaderTemplateList::fetch("shader/baddef.sht"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        FoundationDebug::setStrict(false);
        teardownWorld(false);     // the failed constructions leak their half-built templates (the retail code would have crashed)
    }

    // =================================================================================================================================
    void testShaderWithoutCustomizationData()
    {
        freshWorld();
        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/std.sht");
        const Shader *s = st->fetchShader();
        const CustomizableShader *cs = dynamic_cast<const CustomizableShader *>(s);
        CHECK(cs != nullptr);
        if (cs)
        {
            CHECK(cs->obeysCustomizationData());
            CHECK(cs->convertToModifiableShader() == s);
            CHECK(cs->isModified());                                    // constructed modified
            CHECK_EQ(cs->getIntValues().size(), 7);
            for (size_t i = 0; i < 7; ++i) CHECK_EQ(cs->getIntValues()[i], 0);
            CHECK(cs->getCustomizationData() == nullptr);
            // all-zero values: ambient = entry 0, diffuse = entry 0, textures index 0, texture factor = tf entry 0
            const StaticShader &ss = cs->prepareToView();
            CHECK(!cs->isModified());
            Material m;
            CHECK(ss.getMaterial(TAG_STR("MT00"), m));
            CHECK(colorIs(m.getAmbientColor(), bodyPalette[0]));
            CHECK(colorIs(m.getDiffuseColor(), bodyPalette[0]));
            CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/p0.dds");
            CHECK_STR(textureNameOf(ss, TAG_STR("TXB0")), "texture/q0.dds");
            uint32_t tf = 0;
            CHECK(ss.getTextureFactor(TAG_STR("TF00"), tf) && tf == argbOf(tfPalette[0]));
            CHECK(ss.getTextureFactor(TAG_STR("TF01"), tf) && tf == 0x01020304u);        // untouched
            // the base shader is returned: getStaticShader / usesVertexShader / alter forward to it
            CHECK(cs->getStaticShader() == &ss);
            CHECK(const_cast<CustomizableShader *>(cs)->getStaticShader() == &ss);
            CHECK_EQ(cs->usesVertexShader(), ss.usesVertexShader());
            CHECK(cs->alter(0.5f) == 0.0f);                              // returns the constant 0
            // prepareToView again: nothing modified, same shader, no reapplication needed
            CHECK(&cs->prepareToView() == &ss);
            // a second prepareToView does not touch the materials a caller changed in between (no reapplication)
            Material changed;
            changed.setAmbientColor(VectorArgb(1.f, 0.25f, 0.5f, 0.75f));
            const_cast<StaticShader &>(ss).setMaterial(TAG_STR("MT00"), changed);
            cs->prepareToView();
            CHECK(ss.getMaterial(TAG_STR("MT00"), m) && nearFloat(m.getAmbientColor().r, 0.25f));
        }
        s->release();
        st->release();
        teardownWorld();
    }

    // sets a variable through the CustomizationData of the test
    void setVar(CustomizationData &cd, const char *path, int value)
    {
        RangedIntCustomizationVariable *v = static_cast<RangedIntCustomizationVariable *>(cd.findVariable(path));
        CHECK(v != nullptr);
        if (v) v->setValue(value);
    }
    int getVar(const CustomizationData &cd, const char *path)
    {
        const RangedIntCustomizationVariable *v = static_cast<const RangedIntCustomizationVariable *>(cd.findConstVariable(path));
        return v ? v->getValue() : -12345;
    }

    struct Row { int value, lo, hi; };
    void collectRow(const std::string &path, const CustomizationVariable *v, void *ctx)
    {
        const RangedIntCustomizationVariable *r = static_cast<const RangedIntCustomizationVariable *>(v);
        Row row; row.value = r->getValue(); r->getRange(row.lo, row.hi);
        (*static_cast<std::map<std::string, Row> *>(ctx))[path] = row;
    }

    void testCustomizationData()
    {
        freshWorld();
        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/std.sht");
        CustomizableShader *cs = static_cast<CustomizableShader *>(st->fetchModifiableShader());
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();

        // addCustomizationVariables: "/private/" or "/shared_owner/" + the variable name; ranges and defaults come from the factories
        cs->addCustomizationVariables(*cd);
        std::map<std::string, Row> rows;
        cd->iterateOverConstVariables(collectRow, &rows, true);
        CHECK_EQ(rows.size(), 7);
        const struct { const char *path; int value, lo, hi; } expected[] = {
            { "/private/ambient_var", 1, 0, 4 }, { "/shared_owner/diffuse_var", 2, 0, 4 }, { "/private/diffuse_var", 0, 0, 4 }, { "/shared_owner/tex_var", 1, 0, 3 },
            { "/private/tex2_var", 0, 0, 2 }, { "/shared_owner/unused_var", 3, 0, 4 }, { "/shared_owner/tf_var", 1, 0, 3 },
        };
        for (size_t i = 0; i < 7; ++i)
        {
            std::map<std::string, Row>::const_iterator r = rows.find(expected[i].path);
            CHECK(r != rows.end());
            if (r != rows.end()) CHECK(r->second.value == expected[i].value && r->second.lo == expected[i].lo && r->second.hi == expected[i].hi);
        }
        // a second call finds everything already there and adds nothing
        cs->addCustomizationVariables(*cd);
        rows.clear();
        cd->iterateOverConstVariables(collectRow, &rows, true);
        CHECK_EQ(rows.size(), 7);

        // setCustomizationData: loads the current values, registers the modification callback, keeps a reference
        CHECK_EQ(cd->getReferenceCount(), 1);
        cs->setCustomizationData(cd);
        CHECK_EQ(cd->getReferenceCount(), 2);
        CHECK(cs->getCustomizationData() == cd);
        CHECK(cs->isModified());
        const int expectedDefaults[] = { 1, 2, 0, 1, 0, 3, 1 };
        for (size_t i = 0; i < 7; ++i) CHECK_EQ(cs->getIntValues()[i], expectedDefaults[i]);
        cs->setCustomizationData(cd);                                   // same instance: nothing happens
        CHECK_EQ(cd->getReferenceCount(), 2);

        const StaticShader &ss = cs->prepareToView();
        Material m;
        uint32_t tf = 0;
        CHECK(ss.getMaterial(TAG_STR("MT00"), m));
        CHECK(colorIs(m.getAmbientColor(), bodyPalette[1]) && colorIs(m.getDiffuseColor(), bodyPalette[2]));
        CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/p1.dds");
        CHECK_STR(textureNameOf(ss, TAG_STR("TXB0")), "texture/q0.dds");
        CHECK(ss.getTextureFactor(TAG_STR("TF00"), tf) && tf == argbOf(tfPalette[1]));
        CHECK(!cs->isModified());

        //-- modifications arrive through the callback and are applied by the next prepareToView
        setVar(*cd, "/private/ambient_var", 3);
        CHECK(cs->isModified());
        CHECK_EQ(cs->getIntValues()[0], 3);
        cs->prepareToView();
        CHECK(ss.getMaterial(TAG_STR("MT00"), m) && colorIs(m.getAmbientColor(), bodyPalette[3]) && colorIs(m.getDiffuseColor(), bodyPalette[2]));
        setVar(*cd, "/shared_owner/tex_var", 2);
        setVar(*cd, "/private/tex2_var", 1);
        setVar(*cd, "/shared_owner/tf_var", 2);
        setVar(*cd, "/shared_owner/diffuse_var", 0);
        cs->prepareToView();
        CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/p2.dds");
        CHECK_STR(textureNameOf(ss, TAG_STR("TXB0")), "texture/q1.dds");
        CHECK(ss.getTextureFactor(TAG_STR("TF00"), tf) && tf == argbOf(tfPalette[2]));
        CHECK(ss.getMaterial(TAG_STR("MT00"), m) && colorIs(m.getDiffuseColor(), bodyPalette[0]));
        // writing the value a variable already has signals the callback but changes nothing
        setVar(*cd, "/private/ambient_var", 3);
        CHECK(!cs->isModified());
        // out-of-range writes are ignored by the variable itself
        setVar(*cd, "/shared_owner/tex_var", 3);
        CHECK(!cs->isModified());
        CHECK_EQ(getVar(*cd, "/shared_owner/tex_var"), 2);

        // the colours of the palette variables, in variable order
        CustomizableShader::StringVector names;
        CustomizableShader::PackedArgbVector colors;
        CHECK(cs->getHueInfo(names, colors));
        CHECK_EQ(names.size(), 4);
        CHECK_EQ(colors.size(), 4);
        if (names.size() == 4 && colors.size() == 4)
        {
            CHECK_STR(names[0]->c_str(), "ambient_var"); CHECK_STR(names[1]->c_str(), "diffuse_var"); CHECK_STR(names[2]->c_str(), "diffuse_var"); CHECK_STR(names[3]->c_str(), "tf_var");
            CHECK_EQ(colors[0].getArgb(), argbOf(bodyPalette[3]));
            CHECK_EQ(colors[1].getArgb(), argbOf(bodyPalette[0]));
            CHECK_EQ(colors[2].getArgb(), argbOf(bodyPalette[0]));
            CHECK_EQ(colors[3].getArgb(), argbOf(tfPalette[2]));
        }

        //-- a second shader of the same template on the same CustomizationData follows it too; the first keeps working
        CustomizableShader *other = static_cast<CustomizableShader *>(st->fetchModifiableShader());
        other->setCustomizationData(cd);
        CHECK_EQ(cd->getReferenceCount(), 3);
        setVar(*cd, "/shared_owner/tex_var", 0);
        const StaticShader &os = other->prepareToView();
        CHECK(&os != &ss);
        CHECK_STR(textureNameOf(os, TAG_STR("TXA0")), "texture/p0.dds");
        cs->prepareToView();
        CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/p0.dds");
        other->release();                                              // releases its reference and its callback
        CHECK_EQ(cd->getReferenceCount(), 2);
        setVar(*cd, "/shared_owner/tex_var", 1);                       // must not touch the destroyed shader
        CHECK(cs->isModified());

        //-- detaching: nullptr drops the reference and the callback
        cs->setCustomizationData(nullptr);
        CHECK_EQ(cd->getReferenceCount(), 1);
        CHECK(cs->getCustomizationData() == nullptr);
        cs->prepareToView();
        setVar(*cd, "/shared_owner/tex_var", 2);
        CHECK(!cs->isModified());

        //-- palette references balanced: body.pal is held by three template factories, three PaletteColorCustomizationVariables in the CustomizationData and this fetch
        {
            const TemporaryCrcString body("palette/body.pal", true);
            PaletteArgb *bp = PaletteArgbList::fetch(body, false);
            CHECK(bp && bp->getReferenceCount() == 3 + 3 + 1);
            if (bp) bp->release();
        }
        cs->release();
        cd->release();                                   // destroys the variables
        {
            const TemporaryCrcString body("palette/body.pal", true);
            PaletteArgb *bp = PaletteArgbList::fetch(body, false);
            CHECK(bp && bp->getReferenceCount() == 3 + 1);
            if (bp) bp->release();
        }
        st->release();
        teardownWorld();
    }

    // variables the CustomizationData already holds are used as they are (different range); missing ones leave the value alone
    void testForeignVariables()
    {
        freshWorld();
        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/std.sht");
        CustomizableShader *cs = static_cast<CustomizableShader *>(st->fetchModifiableShader());
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();
        // wider ranges than the template's: out-of-range values reach the shader (palette entry index 7 of 4; texture index 9 of 3 / -1)
        cd->addVariableTakeOwnership("/private/ambient_var", new BasicRangedIntCustomizationVariable(0, 7, 10));
        cd->addVariableTakeOwnership("/shared_owner/tex_var", new BasicRangedIntCustomizationVariable(-5, 9, 10));
        cd->addVariableTakeOwnership("/private/tex2_var", new BasicRangedIntCustomizationVariable(-5, -1, 10));
        cs->addCustomizationVariables(*cd);                           // adds only the missing four
        cs->setCustomizationData(cd);
        CHECK_EQ(cs->getIntValues()[0], 7);
        CHECK_EQ(cs->getIntValues()[3], 9);
        CHECK_EQ(cs->getIntValues()[4], -1);
        const StaticShader &ss = cs->prepareToView();
        Material m;
        CHECK(ss.getMaterial(TAG_STR("MT00"), m));
        CHECK(colorIs(m.getAmbientColor(), bodyPalette[0]));            // PaletteArgb::getEntry(7) of 4 entries: silent clamp to entry 0
        CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/p2.dds");   // 9 -> count - 1 = 2
        CHECK_STR(textureNameOf(ss, TAG_STR("TXB0")), "texture/q0.dds");   // -1 -> 0 (base 3)

        // a CustomizationData without the variables: the values stay zero
        CustomizableShader *bare = static_cast<CustomizableShader *>(st->fetchModifiableShader());
        CustomizationData *empty = new CustomizationData(owner);
        empty->fetch();
        bare->setCustomizationData(empty);
        for (size_t i = 0; i < 7; ++i) CHECK_EQ(bare->getIntValues()[i], 0);
        bare->release();
        empty->release();
        cs->release();
        cd->release();
        st->release();
        teardownWorld();
    }

    // a template with no palette colours has no hue info; one without any variable ignores setCustomizationData
    void testTextureOnlyAndEmpty()
    {
        freshWorld();
        gl().files["shader/texonly.sht"] = form("CSHD", { form("0001", { baseSsht(), txtr({ "texture/p0.dds", "texture/p1.dds" }, { tx1d(TAG_STR("TXA0"), 0, 2, "only_var", false, 0) }) }) });
        gl().files["shader/empty.sht"] = form("CSHD", { form("0001", { baseSsht() }) });
        const ShaderTemplate *t1 = ShaderTemplateList::fetch("shader/texonly.sht");
        const ShaderTemplate *t2 = ShaderTemplateList::fetch("shader/empty.sht");
        CustomizableShader *s1 = static_cast<CustomizableShader *>(t1->fetchModifiableShader());
        CustomizableShader *s2 = static_cast<CustomizableShader *>(t2->fetchModifiableShader());
        CustomizableShader::StringVector names;
        CustomizableShader::PackedArgbVector colors;
        names.push_back(nullptr); colors.push_back(PackedArgb(1u));
        CHECK(!s1->getHueInfo(names, colors));          // cleared on entry, nothing added, false
        CHECK(names.empty() && colors.empty());
        CHECK_EQ(t2->getCustomizationVariableCount(), 0);
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();
        s2->setCustomizationData(cd);                   // no variables: ignored, no reference taken
        CHECK_EQ(cd->getReferenceCount(), 1);
        CHECK(s2->getCustomizationData() == nullptr);
        const StaticShader &ss = s2->prepareToView();
        CHECK_STR(textureNameOf(ss, TAG_STR("TXA0")), "texture/base_a.dds");     // the base shader untouched
        s1->addCustomizationVariables(*cd);
        CHECK_EQ(getVar(*cd, "/shared_owner/only_var"), 0);
        s1->release(); s2->release(); cd->release(); t1->release(); t2->release();
        teardownWorld();
    }

    // reference counting of the template and the shader instances
    void testReferenceCounting()
    {
        freshWorld();
        const ShaderTemplate *t = ShaderTemplateList::fetch("shader/std.sht");
        CHECK_EQ(t->getUsers(), 1);
        const Shader *a = t->fetchShader();
        CHECK_EQ(t->getUsers(), 2);
        CHECK_EQ(a->getUsers(), 1);
        Shader *b = t->fetchModifiableShader();
        CHECK(a != b);                                   // every fetch makes a new CustomizableShader
        CHECK_EQ(t->getUsers(), 3);
        a->release();
        b->release();
        CHECK_EQ(t->getUsers(), 1);
        t->release();
        teardownWorld();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    CrcLowerString::install();
    Object::install(false);
    BasicRangedIntCustomizationVariable::install();
    PaletteColorCustomizationVariable::install();
    CustomizationData::install();
    testLoad();
    testLoadVersion0000();
    testShaderWithoutCustomizationData();
    testCustomizationData();
    testForeignVariables();
    testTextureOnlyAndEmpty();
    testReferenceCounting();
    testFailurePaths();          // last: the failed constructions leak half-built templates (placeholder textures stay alive)
    std::printf("cshd_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() ? 1 : 0;
}
