// cuicombat_bindings_test -- the production bindings of the combat feedback code (CuiCombatBindings::install) on the real game classes: every seam is bound, and the bound
// services answer correctly with no game running (no player creature: no con colour, an invalid intended target, a NULL grammar player).
#include "TestHarness.h"

#include "CombatHudHost.h"
#include "Command.h"
#include "CuiCombatBindings.h"
#include "CuiCombatManager.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesManager.h"
#include "FadingTextAppearance.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiReticle.h"

#include "AbstractFile.h"
#include "CuiStringVariablesData.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CombatHud::reset();
    SwgCuiGroundRadarHost::reset();
    CuiCombatManager::resetServices();
    SwgCuiReticle::resetServices();
    FadingTextAppearance::setRenderHook(nullptr);

    CuiCombatBindings::install();

    const CuiCombatManager::Services &m = CuiCombatManager::services();
    CHECK(m.getPlayerCreature && m.getClientPlayer && m.getPlayer && m.findObject && m.getCreatureLevel && m.getLocalizedName);
    CHECK(m.getPrimaryDefender && m.hasCreatureState && m.asTangibleObject && m.setLookAtTarget && m.enqueueCommand && m.getCommand);
    CHECK(m.setIntendedTarget);                                              // bound to combattarget / combatuntarget through the command queue

    CHECK(CombatHud::services().getIntendedTargetAndCombat && CombatHud::services().enqueuePeaceCommand && CombatHud::services().createReticle);
    CHECK(SwgCuiGroundRadarHost::services().getConColor);
    CHECK(SwgCuiReticle::services().isTargetContained && SwgCuiReticle::services().getAimPoint && SwgCuiReticle::services().project);
    CHECK(FadingTextAppearance::getRenderHook() != nullptr);
    CHECK(CuiStringGrammarManager::getHost() != nullptr);
    CHECK(CuiStringVariablesManager::getHost() != nullptr);

    // with no game: no player, no creature
    CHECK(m.getPlayerCreature() == nullptr);
    CombatHud::ObjectId intended = 77;
    CHECK(!CombatHud::getIntendedTargetAndCombat(intended));
    CHECK_EQ(static_cast<long long>(intended), 0LL);
    CHECK(CuiStringGrammarManager::getHost()->getClientPlayer() == nullptr);
    CHECK(m.findObject(NetworkId(123456)) == nullptr);
    CHECK(!m.getCommand(0x12345678u)->m_addToCombatQueue);
    UIColor color;
    CHECK(!CuiCombatManager::getConColor(nullptr, &color, nullptr));         // no player creature

    // live2: the production ProsePackageManagerClient host (a server system message carrying a prose package used to abort: no host was installed)
    CHECK(ProsePackageManagerClient::getHost() != nullptr);
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);   // every table missing: StringId::localize gives "[table]:text"
        }
        ProsePackage pp;
        pp.stringId = StringId("live2", "prose");
        pp.target.str = Unicode::narrowToWide("Bob");
        pp.target.id = NetworkId(424242);                                      // unknown id: NetworkIdManager answers NULL
        Unicode::String oob;
        OutOfBandPackager::pack(pp, -1, oob);
        ProsePackage complex(true);
        complex.stringId = StringId("live2", "grammar");
        OutOfBandPackager::pack(complex, -1, oob);

        Unicode::String text;
        const int used = ProsePackageManagerClient::appendAllProsePackages(oob, text, 0, 0);
        CHECK_EQ(used, 2);
        CHECK(Unicode::wideToNarrow(text) == "[live2]:prose\n");                // the complex package: no grammar table -> false, result untouched
        CuiStringVariablesData variables;
        variables.targetName = Unicode::narrowToWide("Bob");
        const std::string processed = Unicode::wideToNarrow(ProsePackageManagerClient::getHost()->process(Unicode::narrowToWide("x %TT y"), variables));
        std::printf("process(\"x %%TT y\") -> \"%s\"\n", processed.c_str());
        CHECK(processed.find("%TT") == std::string::npos);                     // CuiStringVariablesManager::process expanded the variable
    }
    CuiCombatBindings::removeTextHosts();
    CHECK(ProsePackageManagerClient::getHost() == nullptr);

    std::printf("cuicombat_bindings_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
