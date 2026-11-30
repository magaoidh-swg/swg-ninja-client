// w13_06_shadow_seams_test -- the ClientObjectHost shadow seams that SoftwareBlendSkeletalShaderPrimitive::prepareToDraw calls for the skeletal ShadowVolume, as bound by
// SetupClientObjectSpecial::bindClientObjectHost.  The expectations are hand-derived:
//   * skeletal shadow type 2 (volumetric) is what shadowSkeletalShadowsIsVolumetric reports; types 0 / 1 are not;
//   * the volume is created with the primitive type 1 (animating) and the shader type 1 when the shader uses a vertex shader, else 0;
//   * ShadowManager::updateShadows: blobs on for skeletalShadows == 1, volumes on for meshShadows || skeletalShadows == 2.
// Without a bound host the seams are the safe defaults (no volume).
#include "ClientObjectServices.h"
#include "SetupClientObjectSpecial.h"
#include "ShadowBlobManager.h"
#include "ShadowManager.h"
#include "ShadowVolume.h"
#include "TestHarness.h"

#include <cstring>
#include <exception>

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        ClientObjectHost::reset();
        const ClientObjectHost defaults = ClientObjectHost::get();
        CHECK(defaults.shadowSkeletalShadowsIsVolumetric && defaults.shadowVolumeCreateAnimating && defaults.shadowVolumeAddSystemPrimitive && defaults.shadowVolumeRenderAppearance);
        CHECK(!defaults.shadowSkeletalShadowsIsVolumetric());
        CHECK(defaults.shadowVolumeCreateAnimating(true, "x") == nullptr);

        SetupClientObjectSpecial::bindClientObjectHost();
        const ClientObjectHost bound = ClientObjectHost::get();
        CHECK(bound.shadowVolumeCreateAnimating != defaults.shadowVolumeCreateAnimating);
        CHECK(bound.shadowSkeletalShadowsIsVolumetric != defaults.shadowSkeletalShadowsIsVolumetric);
        CHECK(bound.shadowVolumeAddSystemPrimitive != defaults.shadowVolumeAddSystemPrimitive);
        CHECK(bound.shadowVolumeRenderAppearance != defaults.shadowVolumeRenderAppearance);

        // the skeletal shadow type
        ShadowManager::resetForTesting();
        CHECK(!bound.shadowSkeletalShadowsIsVolumetric());
        ShadowManager::setSkeletalShadowsSimple(true);
        CHECK_EQ(ShadowManager::getSkeletalShadowType(), 1);
        CHECK(!bound.shadowSkeletalShadowsIsVolumetric());
        CHECK(ShadowBlobManager::getEnabled());                                  // updateShadows: skeletalShadows == 1
        CHECK(!ShadowVolume::getEnabled());
        ShadowManager::setSkeletalShadowsVolumetric(true);
        CHECK_EQ(ShadowManager::getSkeletalShadowType(), 2);
        CHECK(bound.shadowSkeletalShadowsIsVolumetric());
        CHECK(!ShadowBlobManager::getEnabled());
        CHECK(ShadowVolume::getEnabled());                                       // updateShadows: skeletalShadows == 2
        ShadowManager::setSkeletalShadowsNone(true);
        CHECK(!bound.shadowSkeletalShadowsIsVolumetric());
        CHECK(!ShadowBlobManager::getEnabled() && !ShadowVolume::getEnabled());
        ShadowManager::setMeshShadowsVolumetric(true);
        CHECK(ShadowVolume::getEnabled());                                       // meshShadows alone enables the volumes
        ShadowManager::resetForTesting();

        // the ShadowVolume constructor with (shaderType, primitive type 1, name)
        for (int vertexShader = 0; vertexShader < 2; ++vertexShader)
        {
            void *const volume = bound.shadowVolumeCreateAnimating(vertexShader != 0, "appearance/test.mgn");
            CHECK(volume != nullptr);
            const ShadowVolume *const shadowVolume = static_cast<const ShadowVolume *>(volume);
            CHECK_EQ(static_cast<int>(shadowVolume->getPrimitiveType()), static_cast<int>(ShadowVolume::PT_animating));
            CHECK_EQ(static_cast<int>(shadowVolume->getShaderType()), vertexShader ? static_cast<int>(ShadowVolume::ST_vertexShader) : static_cast<int>(ShadowVolume::ST_fixedFunction));
            CHECK_STR(shadowVolume->getDebugName(), "appearance/test.mgn");
            CHECK(shadowVolume->getShadowPrimitiveList().empty());
            bound.shadowVolumeDestroy(volume);
        }
        // the static factory keeps the primitive type 0
        void *const staticVolume = bound.shadowVolumeCreate(false, "static");
        CHECK_EQ(static_cast<int>(static_cast<const ShadowVolume *>(staticVolume)->getPrimitiveType()), static_cast<int>(ShadowVolume::PT_static));
        bound.shadowVolumeDestroy(staticVolume);
        ClientObjectHost::reset();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("w13_06_shadow_seams_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
