// shader_unit_test_part2.inc -- second half of shader_unit_test.cpp (included inside its anonymous namespace; closes it and defines main).

    float expectedMaterialComponent(float base, int c) { return base + 0.01f * static_cast<float>(c); }

    void checkStandardTemplate(const StaticShaderTemplate &t, bool hasScroll)
    {
        // materials: MT00 kept, MTUN (not used by any pass) dropped
        CHECK(t.getMaterialMap() != nullptr);
        if (t.getMaterialMap())
        {
            CHECK_EQ(t.getMaterialMap()->size(), 1);
            StaticShaderTemplate::MaterialMap::const_iterator i = t.getMaterialMap()->find(TAG_STR("MT00"));
            CHECK(i != t.getMaterialMap()->end());
            if (i != t.getMaterialMap()->end())
            {
                const Material &m = i->second;
                CHECK(m.getAmbientColor().a == expectedMaterialComponent(0.5f, 0) && m.getAmbientColor().r == expectedMaterialComponent(0.5f, 1) &&
                      m.getAmbientColor().g == expectedMaterialComponent(0.5f, 2) && m.getAmbientColor().b == expectedMaterialComponent(0.5f, 3));
                CHECK(m.getSpecularColor().b == expectedMaterialComponent(0.5f, 15));
                CHECK(m.getSpecularPower() == 5.f);
            }
        }
        // textures: TXA0 / TXB0 kept (placeholders, names from the NAME chunks), ENVM / TXUN dropped
        CHECK(t.getTextureDataMap() != nullptr);
        if (t.getTextureDataMap())
        {
            CHECK_EQ(t.getTextureDataMap()->size(), 2);
            StaticShaderTemplate::TextureDataMap::const_iterator a = t.getTextureDataMap()->find(TAG_STR("TXA0"));
            StaticShaderTemplate::TextureDataMap::const_iterator b = t.getTextureDataMap()->find(TAG_STR("TXB0"));
            CHECK(a != t.getTextureDataMap()->end() && b != t.getTextureDataMap()->end());
            if (a != t.getTextureDataMap()->end() && b != t.getTextureDataMap()->end())
            {
                CHECK(!a->second.placeholder);
                CHECK_EQ(a->second.addressU, 1); CHECK_EQ(a->second.addressV, 2); CHECK_EQ(a->second.addressW, 3);
                CHECK_EQ(a->second.mipFilter, 2); CHECK_EQ(a->second.minificationFilter, 3); CHECK_EQ(a->second.magnificationFilter, 1);
                CHECK_EQ(a->second.maxAnisotropy, 8);                 // TXM 0002 stores it
                CHECK_EQ(b->second.maxAnisotropy, 1);                 // TXM 0001 does not
                CHECK(a->second.texture != nullptr && b->second.texture != nullptr);
                const char *an = ShaderHost::placeholderTextureName(a->second.texture);
                const char *bn = ShaderHost::placeholderTextureName(b->second.texture);
                CHECK(an && std::string(an) == "texture/a.dds");
                CHECK(bn && std::string(bn) == "texture/b.dds");
            }
        }
        // texture coordinate sets: TCA0=0, NRML=2 kept, TCUN dropped; the dot3 placeholder (set 1) is added because NRML exists without DOT3
        CHECK(t.getTextureCoordinateSetMap() != nullptr);
        if (t.getTextureCoordinateSetMap())
        {
            CHECK_EQ(t.getTextureCoordinateSetMap()->size(), 3);
            uint8_t idx = 99;
            CHECK(t.getTextureCoordinateSetTag(TAG_STR("TCA0"), idx) && idx == 0);
            CHECK(t.getTextureCoordinateSetTag(TAG_STR("NRML"), idx) && idx == 2);
            CHECK(t.getTextureCoordinateSetTag(TAG_STR("DOT3"), idx) && idx == 1);
            CHECK(!t.getTextureCoordinateSetTag(TAG_STR("TCUN"), idx));
            CHECK_EQ(t.getTextureCoordinateSetUsageMask(), 0x07);
            CHECK(t.addedDot3Placeholder());
        }
        CHECK(t.getTextureFactorMap() != nullptr);
        if (t.getTextureFactorMap())
        {
            CHECK_EQ(t.getTextureFactorMap()->size(), 2);
            CHECK_EQ(t.getTextureFactorMap()->find(TAG_STR("TF00"))->second, 0x80ff8040u);
            CHECK_EQ(t.getTextureFactorMap()->find(TAG_STR("TF01"))->second, 0x01020304u);
        }
        if (hasScroll)
        {
            CHECK(t.getTextureScrollMap() != nullptr);
            if (t.getTextureScrollMap())
            {
                CHECK_EQ(t.getTextureScrollMap()->size(), 1);
                const StaticShaderTemplate::TextureScroll &sc = t.getTextureScrollMap()->find(TAG_STR("SCR0"))->second;
                CHECK(sc.u1 == 1.f && sc.v1 == 2.f && sc.u2 == 3.f && sc.v2 == 4.f);
            }
        }
        else
            CHECK(t.getTextureScrollMap() == nullptr);           // SSHT 0000 has no TSNS form
        CHECK(t.getAlphaTestReferenceValueMap() != nullptr);
        if (t.getAlphaTestReferenceValueMap())
        {
            CHECK_EQ(t.getAlphaTestReferenceValueMap()->size(), 1);
            CHECK_EQ(t.getAlphaTestReferenceValueMap()->find(TAG_STR("A128"))->second, 128);
        }
        CHECK(t.getStencilReferenceValueMap() != nullptr);
        if (t.getStencilReferenceValueMap())
        {
            CHECK_EQ(t.getStencilReferenceValueMap()->size(), 1);
            CHECK_EQ(t.getStencilReferenceValueMap()->find(TAG_STR("SRF0"))->second, 0xdeadbeefu);
        }
    }

    void testStaticShaderTemplate()
    {
        for (int version = 0; version <= 1; ++version)
        {
            freshWorld(0x200);
            StaticShaderTemplate::install(false);
            gl().files["shader/std.sht"] = standardShader(version);
            const ShaderTemplate *base = ShaderTemplateList::fetch("Shader\\STD.sht");
            CHECK(base != nullptr);
            const StaticShaderTemplate *t = dynamic_cast<const StaticShaderTemplate *>(base);
            CHECK(t != nullptr);
            if (t)
            {
                CHECK_STR(t->getName().getString(), "shader/std.sht");
                checkStandardTemplate(*t, version == 1);
                CHECK(t->isOpaqueSolid() == false);          // the standard pass blends
                CHECK(t->isCollidable());
                CHECK(t->castsShadows());
                CHECK(t->containsPrecalculatedVertexLighting() == false);
                CHECK_EQ(t->getCustomizationVariableCount(), 0);
                CHECK(t->createCustomizationVariable(0) == nullptr);
                CHECK(t->getShaderEffect().getActiveShaderImplementation() != nullptr);
                CHECK_EQ(t->getShaderImplementationSortKey(), t->getShaderEffect().getShaderImplementationSortKey());
            }
            ShaderTemplateList::fetch("shader/std.sht")->release();      // same template again
            CHECK_EQ(ShaderTemplateList::size(), 1);
            base->release();
            CHECK_EQ(ShaderTemplateList::size(), 0);
            StaticShaderTemplate::remove();
            teardownWorld();
        }
        // an unsupported effect: no active implementation -> the template still loads, maps stay empty, the shader is invalid
        {
            freshWorld(0x101);                     // standardShader needs 2.0
            StaticShaderTemplate::install(false);
            StaticShader::install();
            gl().files["shader/std.sht"] = standardShader(1);
            const ShaderTemplate *t = ShaderTemplateList::fetch("shader/std.sht");
            const StaticShaderTemplate *st = dynamic_cast<const StaticShaderTemplate *>(t);
            CHECK(st && st->getShaderEffect().getActiveShaderImplementation() == nullptr);
            if (st)
            {
                CHECK(st->getMaterialMap() == nullptr && st->getTextureDataMap() == nullptr && st->getTextureFactorMap() == nullptr);
                CHECK(!st->isOpaqueSolid() && !st->isCollidable() && !st->castsShadows());
                const Shader *sh = t->fetchShader();
                const StaticShader *ss = static_cast<const StaticShader *>(sh);
                CHECK(!ss->isValid());
                CHECK_EQ(ss->getPhase(), -1);
                CHECK_EQ(ss->getNumberOfPasses(), 0);
                CHECK_EQ(gl().staticShadersCreated, 0);
                sh->release();
            }
            t->release();
            StaticShader::remove();
            StaticShaderTemplate::remove();
            teardownWorld();
        }
    }

    void testStaticShader()
    {
        freshWorld(0x200);
        StaticShaderTemplate::install(false);
        StaticShader::install();
        gl().files["shader/std.sht"] = standardShader(1);
        const ShaderTemplate *t = ShaderTemplateList::fetch("shader/std.sht");
        const Shader *shared = t->fetchShader();
        const StaticShader *ss = static_cast<const StaticShader *>(shared);
        CHECK(ss->isShared());
        CHECK(ss->isValid());
        CHECK_EQ(ss->getPhase(), 2);                         // MAIN
        CHECK_EQ(ss->getNumberOfPasses(), 1);
        CHECK_EQ(gl().staticShadersCreated, 1);
        CHECK_EQ(ss->getTextureSortKey(), 100);
        CHECK(ss->getShaderImplementationSortKey() == static_cast<const StaticShaderTemplate *>(t)->getShaderImplementationSortKey());
        CHECK(ss->getShaderTemplateSortKey() == static_cast<int>(reinterpret_cast<intptr_t>(t)));
        CHECK(!ss->usesVertexShader());
        CHECK(&ss->prepareToView() == ss);
        CHECK(ss->getStaticShader() == ss);
        CHECK(!ss->obeysCustomizationData());
        CHECK(ss->alter(0.5f) == 3.3e38f);
        CHECK(!ss->obeysLightScale());
        CHECK_STR(ss->getName(), "shader/std.sht");
        CHECK(t->fetchShader() == shared);                   // the template hands out one shared shader
        shared->release();                                   // the extra user
        CHECK_EQ(shared->getUsers(), 1);

        // getters
        Material m; CHECK(ss->getMaterial(TAG_STR("MT00"), m)); CHECK(m.getSpecularPower() == 5.f && m.getAmbientColor().r == expectedMaterialComponent(0.5f, 1));
        CHECK(!ss->getMaterial(TAG_STR("MTUN"), m));
        StaticShaderTemplate::TextureData td; CHECK(ss->getTextureData(TAG_STR("TXA0"), td)); CHECK_EQ(td.maxAnisotropy, 8);
        CHECK(!ss->getTextureData(TAG_STR("TXUN"), td));
        const Texture *tex = nullptr; CHECK(ss->getTexture(TAG_STR("TXB0"), tex)); CHECK(tex != nullptr);
        uint8_t u8 = 0; CHECK(ss->getTextureCoordinateSet(TAG_STR("NRML"), u8) && u8 == 2); CHECK(!ss->getTextureCoordinateSet(TAG_STR("TCUN"), u8));
        uint32_t u32 = 0; CHECK(ss->getTextureFactor(TAG_STR("TF00"), u32) && u32 == 0x80ff8040u); CHECK(!ss->getTextureFactor(TAG_STR("TFUN"), u32));
        StaticShaderTemplate::TextureScroll sc; CHECK(ss->getTextureScroll(TAG_STR("SCR0"), sc) && sc.v2 == 4.f); CHECK(!ss->getTextureScroll(TAG_STR("SCUN"), sc));
        CHECK(ss->getAlphaTestReferenceValue(TAG_STR("A128"), u8) && u8 == 128);
        CHECK(ss->getStencilReferenceValue(TAG_STR("SRF0"), u32) && u32 == 0xdeadbeefu);
        CHECK(ss->hasMaterial(TAG_STR("MT00")) && !ss->hasMaterial(TAG_STR("MTUN")));
        CHECK(ss->hasTexture(TAG_STR("TXA0")) && !ss->hasTexture(TAG_STR("ENVM")));
        CHECK(ss->hasTextureFactor(TAG_STR("TF01")) && ss->hasTextureScroll(TAG_STR("SCR0")) && !ss->hasTextureScroll(TAG_STR("TF01")));
        std::vector<Tag> tags; ss->getTextureTags(tags); CHECK_EQ(tags.size(), 2);
        CHECK(std::find(tags.begin(), tags.end(), TAG_STR("TXA0")) != tags.end() && std::find(tags.begin(), tags.end(), TAG_STR("TXB0")) != tags.end());

        // modifiable shader: copy on write, template and shared shader stay untouched
        StaticShader *mod = static_cast<StaticShader *>(t->fetchModifiableShader());
        CHECK(!mod->isShared());
        CHECK_EQ(mod->getUsers(), 1);
        CHECK_EQ(gl().staticShadersCreated, 2);
        const int updates0 = gl().staticShaderUpdates;
        mod->setTextureFactor(TAG_STR("TF00"), 0x11223344u);
        CHECK_EQ(gl().staticShaderUpdates, updates0 + 1);
        CHECK(mod->getTextureFactor(TAG_STR("TF00"), u32) && u32 == 0x11223344u);
        CHECK(ss->getTextureFactor(TAG_STR("TF00"), u32) && u32 == 0x80ff8040u);
        CHECK_EQ(static_cast<const StaticShaderTemplate *>(t)->getTextureFactorMap()->find(TAG_STR("TF00"))->second, 0x80ff8040u);
        const int w0 = FoundationDebug::getWarningCount();
        mod->setTextureFactor(TAG_STR("TFUN"), 1);            // "Setting non-existant texture factor"
        CHECK_EQ(FoundationDebug::getWarningCount(), w0 + 1);
        CHECK_EQ(gl().staticShaderUpdates, updates0 + 1);
        StaticShaderTemplate::TextureScroll newScroll = { 9.f, 8.f, 7.f, 6.f };
        mod->setTextureScroll(TAG_STR("SCR0"), newScroll);
        CHECK(mod->getTextureScroll(TAG_STR("SCR0"), sc) && sc.u1 == 9.f && sc.v2 == 6.f);
        CHECK(ss->getTextureScroll(TAG_STR("SCR0"), sc) && sc.u1 == 1.f);
        Material nm(VectorArgb(1, 0.1f, 0.2f, 0.3f), VectorArgb(1, 0.4f, 0.5f, 0.6f), VectorArgb(0, 0, 0, 0), VectorArgb(1, 1, 1, 1), 33.f);
        mod->setMaterial(TAG_STR("MT00"), nm);
        CHECK(mod->getMaterial(TAG_STR("MT00"), m) && m == nm);
        CHECK(ss->getMaterial(TAG_STR("MT00"), m) && m.getSpecularPower() == 5.f);
        mod->setAlphaTestReferenceValue(TAG_STR("A128"), 7);
        mod->setStencilReferenceValue(TAG_STR("SRF0"), 99);
        mod->setTextureCoordinateSet(TAG_STR("TCA0"), 5);
        CHECK(mod->getAlphaTestReferenceValue(TAG_STR("A128"), u8) && u8 == 7);
        CHECK(mod->getStencilReferenceValue(TAG_STR("SRF0"), u32) && u32 == 99);
        CHECK(mod->getTextureCoordinateSet(TAG_STR("TCA0"), u8) && u8 == 5);
        CHECK(ss->getTextureCoordinateSet(TAG_STR("TCA0"), u8) && u8 == 0);
        CHECK(mod->addedDot3Placeholder());
        mod->setTextureCoordinateSet(TAG_STR("DOT3"), 4);     // the old-art hack is dropped once DOT3 is set explicitly
        CHECK(!mod->addedDot3Placeholder());
        {
            // the setters have no not-found check: no Warning, the graphics data is updated regardless
            const int w1 = FoundationDebug::getWarningCount(), u1 = gl().staticShaderUpdates;
            mod->setMaterial(TAG_STR("MTUN"), nm);
            mod->setTextureCoordinateSet(TAG_STR("TCUN"), 1);
            mod->setAlphaTestReferenceValue(TAG_STR("AUNK"), 1);
            mod->setStencilReferenceValue(TAG_STR("SUNK"), 1);
            CHECK_EQ(FoundationDebug::getWarningCount(), w1);
            CHECK_EQ(gl().staticShaderUpdates, u1 + 4);
            CHECK(!mod->hasMaterial(TAG_STR("MTUN")) && !mod->getTextureCoordinateSet(TAG_STR("TCUN"), u8));
        }
        // setTexture: replaces the texture, adjusts reference counts, refreshes the sort key
        const int live0 = ShaderHost::placeholderTextureLiveCount();
        const Texture *replacement = ShaderHost::services().fetchTextureByName("texture/replacement.dds");
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), live0 + 1);
        const Texture *oldA = nullptr; CHECK(mod->getTexture(TAG_STR("TXA0"), oldA));
        CHECK_EQ(ShaderHost::placeholderTextureUsers(oldA), 1);          // only the template: the texture map is still shared
        mod->setTexture(TAG_STR("TXA0"), *replacement);                  // copies the map (+1 on every texture), then swaps TXA0
        const Texture *newA = nullptr; CHECK(mod->getTexture(TAG_STR("TXA0"), newA));
        CHECK(newA == replacement);
        CHECK_EQ(ShaderHost::placeholderTextureUsers(oldA), 1);
        CHECK_EQ(ShaderHost::placeholderTextureUsers(replacement), 2);
        CHECK(ss->getTexture(TAG_STR("TXA0"), newA) && newA == oldA);
        mod->setTexture(TAG_STR("TXUN"), *replacement);                  // unknown tag: nothing happens
        CHECK_EQ(ShaderHost::placeholderTextureUsers(replacement), 2);
        ShaderHost::services().textureRelease(replacement);
        // fetchModifiable: a deep copy
        StaticShader *copy = mod->fetchModifiable();
        CHECK(copy->getTextureFactor(TAG_STR("TF00"), u32) && u32 == 0x11223344u);
        CHECK(copy->getTexture(TAG_STR("TXA0"), newA) && newA == replacement);
        CHECK_EQ(ShaderHost::placeholderTextureUsers(replacement), 2);   // mod + the copy
        copy->setTextureFactor(TAG_STR("TF00"), 1);
        CHECK(mod->getTextureFactor(TAG_STR("TF00"), u32) && u32 == 0x11223344u);
        copy->release();
        // convertToModifiableShader on the shared shader: returns a modifiable copy and releases the original
        Shader *converted = shared->convertToModifiableShader();
        CHECK(converted != shared);
        CHECK(!static_cast<StaticShader *>(converted)->isShared());
        CHECK_EQ(converted->getUsers(), 1);
        converted->release();
        CHECK_EQ(gl().staticShadersCreated, gl().staticShadersDestroyed + 1);       // only `mod` is still alive (the shared one was released by the conversion)
        mod->release();
        t->release();
        CHECK_EQ(gl().staticShadersCreated, gl().staticShadersDestroyed);
        StaticShader::remove();
        StaticShaderTemplate::remove();
        teardownWorld();
    }

    // =================================================================================================================================
    void testSwitchers()
    {
        Random::install(12345);
        // ---- DFST: state returned then advanced, wrap at n
        {
            Bytes b = form("DFST", { chunk("0000", IffWriter().put32(3)) });
            Iff iff(b);
            std::unique_ptr<SwitcherTemplate> st(SwitcherTemplate::create(iff));
            CHECK(st != nullptr);
            std::unique_ptr<Switcher> sw(st->create());
            CHECK(!sw->needsAlter());
            CHECK_EQ(sw->getNumberOfStates(), 3);
            const int expect[] = { 0, 1, 2, 0, 1, 2, 0 };
            for (size_t i = 0; i < 7; ++i) CHECK_EQ(sw->getState(), expect[i]);
        }
        // ---- DTST: n=3, frame 1.0
        {
            Bytes b = form("DTST", { chunk("0000", IffWriter().put32(3).putFloat(1.0f)) });
            Iff iff(b);
            std::unique_ptr<SwitcherTemplate> st(SwitcherTemplate::create(iff));
            std::unique_ptr<Switcher> sw(st->create());
            CHECK(sw->needsAlter());
            CHECK_EQ(sw->getState(), 0);
            sw->alter(0.9f); CHECK_EQ(sw->getState(), 0);
            sw->alter(0.2f); CHECK_EQ(sw->getState(), 1);
            sw->alter(2.5f); CHECK_EQ(sw->getState(), 0);        // 0.1 + 2.5 = 2.6 -> two steps: 1 -> 0
            sw->alter(0.3f); CHECK_EQ(sw->getState(), 0);        // 0.6 + 0.3 = 0.9 < 1
            sw->alter(0.2f); CHECK_EQ(sw->getState(), 1);
        }
        // ---- DPPT: n=3 min=max=1: 0,1,2,1,0,1,...
        {
            Bytes b = form("DPPT", { chunk("0000", IffWriter().put32(3).putFloat(1.0f).putFloat(1.0f)) });
            Iff iff(b);
            std::unique_ptr<SwitcherTemplate> st(SwitcherTemplate::create(iff));
            std::unique_ptr<Switcher> sw(st->create());
            const int expect[] = { 1, 2, 1, 0, 1, 2 };
            CHECK_EQ(sw->getState(), 0);
            for (size_t i = 0; i < 6; ++i) { sw->alter(1.0f); CHECK_EQ(sw->getState(), expect[i]); }
        }
        // ---- DRTS min=max=1 behaves like DTST
        {
            Bytes b = form("DRTS", { chunk("0000", IffWriter().put32(4).putFloat(1.0f).putFloat(1.0f)) });
            Iff iff(b);
            std::unique_ptr<SwitcherTemplate> st(SwitcherTemplate::create(iff));
            std::unique_ptr<Switcher> sw(st->create());
            for (int i = 1; i <= 9; ++i) { sw->alter(1.0f); CHECK_EQ(sw->getState(), i % 4); }
        }
        // ---- DRFS / DRFT: states stay in range and the random ones are used
        {
            Bytes b = form("DRFS", { chunk("0000", IffWriter().put32(5)) });
            Iff iff(b);
            std::unique_ptr<SwitcherTemplate> st(SwitcherTemplate::create(iff));
            std::unique_ptr<Switcher> sw(st->create());
            bool seen[5] = { false, false, false, false, false };
            for (int i = 0; i < 200; ++i) { const int s = sw->getState(); CHECK(s >= 0 && s < 5); if (s >= 0 && s < 5) seen[s] = true; }
            CHECK(seen[0] && seen[1] && seen[2] && seen[3] && seen[4]);
            Bytes b2 = form("DRFT", { chunk("0000", IffWriter().put32(5).putFloat(0.5f).putFloat(2.0f)) });
            Iff iff2(b2);
            std::unique_ptr<SwitcherTemplate> st2(SwitcherTemplate::create(iff2));
            std::unique_ptr<Switcher> sw2(st2->create());
            for (int i = 0; i < 500; ++i) { sw2->alter(0.3f); const int s = sw2->getState(); CHECK(s >= 0 && s < 5); }
        }
        // unknown switcher: NULL
        {
            Bytes b = form("XXXX", { chunk("0000", IffWriter().put32(1)) });
            Iff iff(b);
            CHECK(SwitcherTemplate::create(iff) == nullptr);
        }
        Random::remove();
    }

    void testSwitchShaders()
    {
        freshWorld(0x200);
        StaticShaderTemplate::install(false);
        StaticShader::install();
        SwitchShaderTemplate::install();
        SwitchTextureShaderTemplate::install();
        CHECK_EQ(ShaderTemplateList::registeredTypeCount(), 3);

        // ---- SWSH: DFST (3 states) over 3 children (two inline SSHT, the third a NAME reference)
        gl().files["shader/child.sht"] = standardShader(1);
        Bytes dfst = form("DFST", { chunk("0000", IffWriter().put32(3)) });
        Bytes swsh = form("SWSH", { form("0000", { dfst, standardShader(1), standardShader(1), nameChunk("shader/child.sht") }) });
        gl().files["shader/sw.sht"] = swsh;
        const ShaderTemplate *t = ShaderTemplateList::fetch("shader/sw.sht");
        const SwitchShaderTemplate *st = dynamic_cast<const SwitchShaderTemplate *>(t);
        CHECK(st != nullptr);
        if (st)
        {
            CHECK_EQ(st->getShaderTemplates()->size(), 3);
            CHECK(!st->isOpaqueSolid());          // the children blend
            CHECK(st->isCollidable() && st->castsShadows());
            const Shader *sh = t->fetchShader();
            const SwitchShader *sw = static_cast<const SwitchShader *>(sh);
            CHECK_EQ(sw->getNumberOfChildren(), 3);
            CHECK(sw->getStaticShader() == nullptr);
            CHECK(!sw->obeysCustomizationData());
            CHECK(sh->convertToModifiableShader() == sh);
            CHECK(sw->alter(1.f) == 0.f);
            const StaticShader &s0 = sw->prepareToView();         // state 0 -> advances to 1
            const StaticShader &s1 = sw->prepareToView();         // state 1 -> advances to 2
            const StaticShader &s2 = sw->prepareToView();
            CHECK(&s0 != &s1 && &s1 != &s2);
            CHECK(s0.isValid());
            CHECK_EQ(sw->getCurrentState(), 0);                   // wrapped
            // the child referenced by NAME is the very template the list holds for that file
            const ShaderTemplate *named = ShaderTemplateList::fetch("shader/child.sht");
            CHECK(named == (*st->getShaderTemplates())[2]);
            named->release();
            sh->release();
        }
        t->release();

        // ---- SWTS: base shader + DTST (frame 1.0, 3 states) + 3 texture overrides
        gl().files["shader/base.sht"] = standardShader(1);
        Bytes dtst = form("DTST", { chunk("0000", IffWriter().put32(3).putFloat(1.0f)) });
        std::vector<Bytes> kids = { nameChunk("shader/base.sht"), dtst };
        const char *names[] = { "texture/o0.dds", "texture/o1.dds", "texture/o2.dds" };
        for (int i = 0; i < 3; ++i) kids.push_back(chunk("TEXT", IffWriter().put32(TAG_STR("TXA0")).putString(names[i])));
        gl().files["shader/swts.sht"] = form("SWTS", { form("0000", kids) });
        t = ShaderTemplateList::fetch("shader/swts.sht");
        const SwitchTextureShaderTemplate *tt = dynamic_cast<const SwitchTextureShaderTemplate *>(t);
        CHECK(tt != nullptr);
        if (tt)
        {
            CHECK_EQ(tt->getShaders()->size(), 3);
            CHECK(!tt->isOpaqueSolid());
            const Shader *sh = t->fetchShader();
            const SwitchTextureShader *sw = static_cast<const SwitchTextureShader *>(sh);
            CHECK(sw->getStaticShader() == nullptr);
            CHECK(!sw->obeysCustomizationData());
            for (int state = 0; state < 3; ++state)
            {
                if (state) sw->alter(1.0f);
                CHECK_EQ(sw->getCurrentState(), state);
                const StaticShader &cur = sw->prepareToView();
                const Texture *tex = nullptr;
                CHECK(cur.getTexture(TAG_STR("TXA0"), tex));
                const char *n = ShaderHost::placeholderTextureName(tex);
                CHECK(n && std::string(n) == names[state]);
                const Texture *other = nullptr;
                CHECK(cur.getTexture(TAG_STR("TXB0"), other));       // the other textures are the base shader's
                CHECK(std::string(ShaderHost::placeholderTextureName(other)) == "texture/b.dds");
            }
            sw->alter(1.0f); CHECK_EQ(sw->getCurrentState(), 0);
            sh->release();
        }
        t->release();
        SwitchTextureShaderTemplate::remove();
        SwitchShaderTemplate::remove();
        StaticShader::remove();
        StaticShaderTemplate::remove();
        teardownWorld();
    }

    // =================================================================================================================================
    ShaderTemplate *nullCreate(const CrcString &, Iff &) { return nullptr; }

    void testShaderTemplateList()
    {
        freshWorld(0x200);
        StaticShaderTemplate::install(false);
        StaticShader::install();
        gl().files["shader/std.sht"] = standardShader(1);
        gl().files["shader/defaultshader.sht"] = standardShader(1);
        gl().files["shader/ref.sht"] = nameChunk("shader/std.sht");
        // identity and reference counting
        const ShaderTemplate *a = ShaderTemplateList::fetch("shader/std.sht");
        const ShaderTemplate *b = ShaderTemplateList::fetch("SHADER\\Std.sht");
        CHECK(a == b);
        CHECK_EQ(a->getUsers(), 2);
        b->release();
        CHECK_EQ(a->getUsers(), 1);
        CHECK(ShaderTemplateList::fetchNoCreate("shader/other.sht") == nullptr);
        const ShaderTemplate *c = ShaderTemplateList::fetchNoCreate("shader/std.sht");
        CHECK(c == a);
        c->release();
        // a NAME-only file is an indirection: fetching it yields the referenced template
        {
            const ShaderTemplate *r = ShaderTemplateList::fetch("shader/ref.sht");
            CHECK(r == a);
            CHECK_EQ(ShaderTemplateList::size(), 1);
            r->release();
        }
        a->release();
        CHECK_EQ(ShaderTemplateList::size(), 0);
        // missing file -> Warning + default shader, registered under the requested name
        {
            const int w = FoundationDebug::getWarningCount();
            const ShaderTemplate *m = ShaderTemplateList::fetch("shader/missing.sht");
            CHECK(m != nullptr);
            CHECK_EQ(FoundationDebug::getWarningCount(), w + 1);
            CHECK_STR(m->getName().getString(), "shader/missing.sht");
            m->release();
        }
        // fetchShader / fetchModifiableShader helpers
        {
            const Shader *s = ShaderTemplateList::fetchShader("shader/std.sht");
            CHECK(s != nullptr);
            CHECK_EQ(ShaderTemplateList::size(), 1);            // the shader keeps its template alive
            Shader *mod = ShaderTemplateList::fetchModifiableShader("shader/std.sht");
            CHECK(mod != nullptr && mod != s);
            mod->release();
            s->release();
            CHECK_EQ(ShaderTemplateList::size(), 0);
        }
        // unknown tag -> Fatal with the documented text; creation function returning NULL -> Fatal
        {
            FoundationDebug::setThrowOnFatal(true);
            gl().files["shader/bad.sht"] = form("ZZZZ", { chunk("DATA", IffWriter().put8(0)) });
            std::string text;
            try { ShaderTemplateList::fetch("shader/bad.sht"); } catch (const FatalException &e) { text = e.what(); }
            CHECK(text.find("Unknown shader template tag ZZZZ for shader/bad.sht") != std::string::npos);
            CHECK(text.find("SSHT:") != std::string::npos);        // the registered creation functions are listed
            ShaderTemplateList::registerShaderTemplateType(TAG_STR("ZZZZ"), nullCreate);
            text.clear();
            try { ShaderTemplateList::fetch("shader/bad.sht"); } catch (const FatalException &e) { text = e.what(); }
            CHECK(text.find("returned NULL for shader/bad.sht") != std::string::npos);
            ShaderTemplateList::deregisterShaderTemplateType(TAG_STR("ZZZZ"));
        }
        // built-in vertex colour shaders: nine fetches, released again by releaseVertexColorShaderTemplates
        {
            const char *const n[] = { "2d_vertexcolor", "2d_vertexcolora", "3d_vertexcolor", "3d_vertexcolora", "3d_vertexcolorac", "3d_vertexcoloraz", "3d_vertexcolorz", "3d_vertexcolorlz", "bad_vertex_shader" };
            for (size_t i = 0; i < 9; ++i) gl().files[std::string("shader/") + n[i] + ".sht"] = standardShader(1);
            ShaderTemplateList::preloadVertexColorShaderTemplates();
            CHECK(&ShaderTemplateList::get2dVertexColorStaticShader() != &ShaderTemplateList::get2dVertexColorAStaticShader());
            CHECK(ShaderTemplateList::getBadVertexShaderStaticShader() != nullptr);
            CHECK_STR(ShaderTemplateList::get3dVertexColorLZStaticShader().getName(), "shader/3d_vertexcolorlz.sht");
            CHECK_STR(ShaderTemplateList::get2dVertexColorStaticShader().getName(), "shader/2d_vertexcolor.sht");
            ShaderTemplateList::releaseVertexColorShaderTemplates();
            CHECK(ShaderTemplateList::getBadVertexShaderStaticShader() == nullptr);
        }
        StaticShader::remove();
        StaticShaderTemplate::remove();
        teardownWorld();
    }

    // =================================================================================================================================
    // the Gl_api binding: the four Graphics wrappers and the cached capability
    namespace gltable
    {
        int calls[4] = { 0, 0, 0, 0 };
        int cap = 0x104;
        int __cdecl getCap() { return cap; }
        ShaderImplementationGraphicsData *__cdecl createImpl(const ShaderImplementation &) { ++calls[0]; return new ImplGd; }
        StaticShaderGraphicsData *__cdecl createStatic(const StaticShader &) { ++calls[1]; return new StaticGd; }
        ShaderImplementationPassVertexShaderGraphicsData *__cdecl createVs(const ShaderImplementationPassVertexShader &) { ++calls[2]; return new VsGd; }
        ShaderImplementationPassPixelShaderProgramGraphicsData *__cdecl createPs(const ShaderImplementationPassPixelShaderProgram &) { ++calls[3]; return new PsGd; }
    }

    void testGlApiBinding()
    {
        static Gl_api api;
        std::memset(&api, 0, sizeof(api));
        api.getShaderCapability = gltable::getCap;
        api.createShaderImplementationGraphicsData = gltable::createImpl;
        api.createStaticShaderGraphicsData = gltable::createStatic;
        api.createVertexShaderData = gltable::createVs;
        api.createPixelShaderProgramData = gltable::createPs;
        freshWorld(0);
        ShaderHost::bindGlApi(&api);
        ShaderHost::services().loadFile = hostLoadFile;
        ShaderHost::services().fileExists = hostFileExists;
        CHECK_EQ(ShaderHost::services().getShaderCapability(), 0x104);
        StaticShaderTemplate::install(false);
        StaticShader::install();
        gl().files["vertex_program/test.vsh"] = Bytes{ 'x' };
        gl().files["pixel_program/test.psh"] = form("PSHP", { form("0000", { chunk("PSRC", IffWriter().putString("s")), chunk("PEXE", IffWriter().put32(0xFFFF0104u)) }) });
        PassSpec vs = simplePass(9); vs.useVertexShader = true; vs.stages.clear();
        PassSpec ps = simplePass(9); ps.stages.clear(); ps.pixelProgram = "pixel_program/test.psh"; ps.samplers.push_back(std::make_pair(0, TAG_STR("MAIN")));
        Bytes effect = effectForm(1, { implForm(7, { passForm(vs) }, MAIN, { 0x200 }, {}), implForm(7, { passForm(ps) }, MAIN, { 0x104 }, {}) });
        gl().files["effect/gl.eft"] = effect;
        gl().files["shader/gl.sht"] = form("SSHT", { form("0001", { nameChunk("effect/gl.eft") }) });
        const ShaderTemplate *t = ShaderTemplateList::fetch("shader/gl.sht");
        const Shader *s = t->fetchShader();
        CHECK_EQ(gltable::calls[0], 1);          // only the 1.4 implementation is supported
        CHECK_EQ(gltable::calls[1], 1);
        CHECK_EQ(gltable::calls[3], 1);
        CHECK(static_cast<const StaticShader *>(s)->isValid());
        s->release();
        t->release();
        StaticShader::remove();
        StaticShaderTemplate::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
        ShaderTemplateList::remove();
        ShaderHost::resetToDefaults();
    }

    void testUnimplementedAccounting()
    {
        ShaderHost::resetToDefaults();
        const size_t before = ShaderHost::unimplementedLog().size();
        ShaderHost::services().createStaticShaderGraphicsData(*static_cast<const StaticShader *>(nullptr));     // the default hook never dereferences it
        ShaderHost::services().createStaticShaderGraphicsData(*static_cast<const StaticShader *>(nullptr));
        CHECK_EQ(ShaderHost::unimplementedLog().size(), before + 1);        // logged once
        CHECK(ShaderHost::unimplementedLog().back().find("createStaticShaderGraphicsData") != std::string::npos);
    }
}


static void step(const char *name) { std::printf("[%s]", name); std::puts(""); }

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        PerThreadData::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        CrcLowerString::install();

        step("testCapability"); testCapability();
        step("testOptionTags"); testOptionTags();
        step("testMaterial"); testMaterial();
        step("testPassVersions"); testPassVersions();
        step("testVertexAndPixelShaders"); testVertexAndPixelShaders();
        step("testImplementationVersions"); testImplementationVersions();
        step("testImplementationQueries"); testImplementationQueries();
        step("testImplementationListAndEffects"); testImplementationListAndEffects();
        step("testStaticShaderTemplate"); testStaticShaderTemplate();
        step("testStaticShader"); testStaticShader();
        step("testSwitchers"); testSwitchers();
        step("testSwitchShaders"); testSwitchShaders();
        step("testShaderTemplateList"); testShaderTemplateList();
        step("testGlApiBinding"); testGlApiBinding();
        step("testUnimplementedAccounting"); testUnimplementedAccounting();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s", e.what());
        std::puts("");
        return 3;
    }
    std::printf("shader_unit_test: %d checks, %d failures", checks(), failures());
    std::puts("");
    return failures() ? 1 : 0;
}
