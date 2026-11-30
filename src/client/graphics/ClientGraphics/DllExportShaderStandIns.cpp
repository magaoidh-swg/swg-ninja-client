// the 7 DllExport names whose real classes are reconstructed by client-graphics-shaders
// DllExportShaderStandIns.cpp -- exports Material::Material / ~Material, StaticShader::containsPrecalculatedVertexLighting and the
// destructors of ShaderImplementationGraphicsData, ShaderImplementationPassPixelShaderProgramGraphicsData,
// ShaderImplementationPassVertexShaderGraphicsData and StaticShaderGraphicsData under their original MSVC-mangled names, for programs that
// host a graphics plugin WITHOUT the engine.  SwgClient_r.exe exports the real swg_client_shader
// members instead (SwgClient/EngineExports.cpp).
// Like DllExportAbi.cpp, this file must not include project headers other than sharedFoundation (the classes collide with project names).
#include "DllExportBridge.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#define SWG_EXPORT __declspec(dllexport)
#define UNIMPLEMENTED(text) DllExportBridge::fatal("UNIMPLEMENTED DllExport " text)

// Material (engine class, 0x44 bytes: ambient, diffuse, emissive, specular as {a, r, g, b} float vectors, then the specular power).
// Material::Material (SwgClient_r.exe) copies VectorArgb::solidWhite into ambient and diffuse
// VectorArgb::solidBlack into emissive and specular, and stores 0 as the specular power; the destructor
// is a bare return. (The constants are written out here: this file may only include sharedFoundation headers.)
class Material
{
public:
    SWG_EXPORT Material()
    {
        static const float solidWhite[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        static const float solidBlack[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        for (int i = 0; i < 4; ++i)
        {
            m_ambient[i] = solidWhite[i];
            m_diffuse[i] = solidWhite[i];
            m_emissive[i] = solidBlack[i];
            m_specular[i] = solidBlack[i];
        }
        m_specularPower = 0.0f;
    }
    SWG_EXPORT ~Material() {}
private:
    float m_ambient[4];        // +0x00
    float m_diffuse[4];        // +0x10
    float m_emissive[4];       // +0x20
    float m_specular[4];       // +0x30
    float m_specularPower;     // +0x40
};
SWG_ORIGINAL_LAYOUT(sizeof(Material) == 0x44, "Material is 0x44 bytes");

// The *GraphicsData classes are the engine-side abstract bases of the plugin's data classes; their destructors are empty.
#define GRAPHICS_DATA_DTOR(cls) \
    class cls { public: SWG_EXPORT virtual ~cls() {} };
GRAPHICS_DATA_DTOR(ShaderImplementationGraphicsData)
GRAPHICS_DATA_DTOR(ShaderImplementationPassPixelShaderProgramGraphicsData)
GRAPHICS_DATA_DTOR(ShaderImplementationPassVertexShaderGraphicsData)
GRAPHICS_DATA_DTOR(StaticShaderGraphicsData)

// StaticShader (engine class): answered by the engine through the hook table (DllExportBridge::EngineHooks).
class StaticShader
{
public:
    SWG_EXPORT bool containsPrecalculatedVertexLighting() const
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->staticShaderContainsPrecalculatedVertexLighting) UNIMPLEMENTED("StaticShader::containsPrecalculatedVertexLighting(void)const");
        return h->staticShaderContainsPrecalculatedVertexLighting(this);
    }
};
