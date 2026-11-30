// no original counterpart: the SMAA 1x pass on a Direct3D 9 device
// ([ClientImprovements] smaa).  Its device objects, the states of its three draws, its capability checks and the search decode self-check.  The plugin
// calls run() from the scene target's composite (Direct3d9SmaaFrame.h).
// Direct3d9Smaa.h
//
// Implements a published algorithm: J. Jimenez, J. I. Echevarria, T. Sousa, D. Gutierrez, "SMAA: Enhanced Subpixel
// Morphological Antialiasing", Computer Graphics Forum 31(2) (Eurographics 2012), and the morphological antialiasing it builds on (A. Reshetov,
// "Morphological Antialiasing", HPG 2009; J. Jimenez et al., "Practical Morphological Antialiasing", GPU Pro 2, 2011).  No code from any other project.
//
// The class takes the device as a parameter and uses no plugin global, so it builds as the static library swg_d3d9_smaa with the tables, the CPU reference
// and the programs (Direct3d9SmaaTables.h, Direct3d9SmaaReference.h, Direct3d9SmaaShaders.h), and the GPU tests (tests/dxvk-visuals/smaa) link it
// without the plugin.  Giving the device back to the plugin's state caches after run() is the plugin's work, not this class's: run() leaves
// the states of the lists below as its draws set them and changes nothing else.
//
// Use:
//   Smaa smaa;
//   (once a frame, between BeginScene and EndScene)  smaa.run(device, sceneTexture, destination)
//   (before every Reset / ResetEx and on the device's lost path)  smaa.release()
//   (the device is destroyed)  smaa.destroy()
// The first run() on a device checks the device's capabilities, makes the programs, the vertex declaration and the two generated textures, and runs the
// self-check.  A failure there makes SMAA unavailable on that device (reason()), and run() then draws nothing and returns false; the caller logs it once.
// The caller gives the device back to its caches after EVERY run(), whatever it returns: a first run() whose self-check failed has drawn the check (it
// sets render target 0 back to the caller's, but the other listed states stay as the check set them), and a run() that fails in a pass has drawn the
// passes before it.
// The edge and weight textures are made at the scene's size at the first run() and again when the size changes or after release().
// After release() the two generated textures are made again at the next run() too; a failure there is not a verdict on the device (the run
// fails and the next one tries again), as for the edge and weight textures.  Only the first run()'s set-up decides availability.  The scene's format is
// checked (CheckDeviceFormat, a texture of that format sampled) at the first run() and again for every new format (a float scene later): a format the
// device does not sample fails that run, not the device.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAA_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAA_H

#include <d3d9.h>

#include <cstdint>
#include <string>
#include <vector>

namespace Direct3d9
{
class Smaa
{
public:
    // What run() writes into the destination: the anti-aliased scene (the product), or a copy of the edge or the weight texture (a test output).
    enum Output
    {
        OutputBlend = 0,
        OutputEdges = 1,
        OutputWeights = 2,
    };

    // Test switches; the product uses none of them.
    struct TestSwitches
    {
        // no self-check at the first run() on a device (the tracing mock of the plugin's tests has no pixels)
        bool skipSelfCheck = false;
        // the search texture the passes bind is a damaged one (every step "goes on", the decode a too coarse bilinear filter would give), while the
        // self-check still compares with the correct tables: the self-check must fail and SMAA must say so (the self-check's negative case)
        bool damageSearchTexture = false;
    };

    struct Statistics
    {
        uint32_t deviceSetups = 0;      // first run() on a device that got as far as the capability checks
        uint32_t textureSetups = 0;     // the edge and weight textures made (first run, a new size, after release())
        uint32_t releases = 0;          // release() calls that freed something
        uint32_t runs = 0;              // run() calls that drew the passes
        uint32_t failures = 0;          // run() calls that drew nothing (unavailable, a mismatched destination, a failed call)
        uint32_t lastWidth = 0, lastHeight = 0;   // the size of the last run()
        int selfCheckPixels = -1;       // pixels compared by the self-check (-1: it did not run)
        int selfCheckDifferences = -1;  // of them, pixels whose weights differ from the CPU reference
        int selfCheckWeighted = -1;     // pixels with a weight in the CPU reference (the pattern is not trivial)
        uint32_t generatedFailures = 0; // runs that could not make the generated textures again after release() (retried at the next run)
        uint32_t formatChecks = 0;      // scene formats checked with CheckDeviceFormat (the first run's, then every new one)
        uint32_t draws = 0;             // the passes' draws the device accepted, the self-check's included (the render statistics' upgrade pass draws)
        // the CPU time of the first run()'s set-up on the device (caps, programs, generated textures, the self-check) and of the
        // self-check within it, in microseconds (0: not run).  The self-check's GetRenderTargetData waits for the GPU to finish the frame so far: the
        // one stall SMAA adds, at its first frame on a device.
        uint32_t setupMicroseconds = 0;
        uint32_t selfCheckMicroseconds = 0;
    };

    // The device states run() (and the self-check of the first run()) may change, and leaves as its draws set them.  Nothing else changes: no other render
    // or sampler state, no texture stage state, no shader constant, no transform, no stream other than 0, no index buffer, no render target other than 0.
    //   render states       kRenderStates
    //   sampler states      kSamplerStates of stages 0 .. kStages - 1
    //   textures            of stages 0 .. kStages - 1
    //   programs            the vertex shader, the pixel shader, the vertex declaration (and so the FVF, which SetVertexDeclaration replaces)
    //   stream 0            DrawPrimitiveUP leaves it NULL, offset 0, stride 0 (Direct3D 9's rule)
    //   render target 0, the depth-stencil surface (NULL during the passes), the viewport and the scissor rectangle (SetRenderTarget resets both to the
    //   whole target: Direct3D 9's rule, and DXVK's)
    // Every render state listed is in the plugin's table of initial states, so the plugin's cache holds a true value for each.
    static const D3DRENDERSTATETYPE kRenderStates[];
    static const size_t kRenderStateCount;
    static const D3DSAMPLERSTATETYPE kSamplerStates[];
    static const size_t kSamplerStateCount;
    static const DWORD kStages = 4;

    Smaa();
    ~Smaa();
    Smaa(const Smaa &) = delete;
    Smaa &operator=(const Smaa &) = delete;

    // The capability checks on the device's caps alone: ps_3_0 and vs_3_0, enough pixel shader instruction slots for the largest program,
    // border addressing, linear minification and magnification, and no POW2 limit on textures (the scene-sized textures are not powers of two and the
    // search reads its edge texture with border addressing).  False with `reason` set.
    static bool capabilitiesFit(const D3DCAPS9 &caps, std::string &reason);

    // The anti-aliased scene (or the test output of setOutput) into `destination`.  `scene`: the scene's colour, a single-sampled texture (A8R8G8B8,
    // X8R8G8B8, or a float format such as A16B16G16R16F: luma is clamped to 0 .. 1, the blend mixes the stored values unclamped).  `destination`: a render
    // target surface of the scene's size that is not the scene (the back buffer, or a texture the scale filter reads next); X8R8G8B8 is written with the
    // colour write mask 0x7.  Called between BeginScene and EndScene.  False when SMAA is unavailable on the device, the sizes differ, the destination is
    // the scene's own level 0 or a call failed (nothing drawn into the destination; see above for the hand-back).
    bool run(IDirect3DDevice9 *device, IDirect3DTexture9 *scene, IDirect3DSurface9 *destination);

    // Frees every object of the DEFAULT pool (the edge and weight textures, the two generated textures).  Before every Reset and ResetEx and on the lost
    // path; the next run() makes them again.  The programs, the declaration, the tables' words and the verdict of the checks stay.
    void release();
    // release() and the programs and the declaration; forgets the device and the verdict (the next run() on any device starts again).
    void destroy();

    void setOutput(Output output) { m_output = output; }
    Output output() const { return m_output; }
    // Takes effect at the next first run() on a device (destroy() first to apply them to the current one).
    void setTestSwitches(const TestSwitches &switches) { m_switches = switches; }

    // False after a failed first run() on the device (reason() says why); true before any run().
    bool available() const { return m_available; }
    const std::string &reason() const { return m_reason; }
    // why the last failed run() drew nothing: reason() when SMAA is unavailable, else what failed (empty after a run that drew)
    const std::string &lastFailure() const { return m_lastFailure; }
    const Statistics &statistics() const { return m_statistics; }

private:
    bool setUpDevice(IDirect3DDevice9 *device, D3DFORMAT sceneFormat);
    bool makeGeneratedTextures(std::string &why);
    bool sceneFormatFits(D3DFORMAT format, std::string &why);
    bool failRun(const std::string &why);
    bool makeTargets(UINT width, UINT height);
    bool selfCheck();
    bool fail(const std::string &reason);
    void bindSampler(DWORD stage, IDirect3DBaseTexture9 *texture, bool linearBorder);
    bool draw(IDirect3DPixelShader9 *program, IDirect3DSurface9 *target, UINT width, UINT height, DWORD colorWriteMask);
    bool drawInto(IDirect3DPixelShader9 *program, IDirect3DTexture9 *target, UINT width, UINT height);
    void setPassStates();

    IDirect3DDevice9 *m_device = nullptr;   // not referenced: the caller owns the device and calls destroy() before it goes
    bool m_deviceReady = false;              // the checks, the programs and the declaration were made for m_device
    bool m_available = true;
    std::string m_reason;
    std::string m_lastFailure;
    D3DFORMAT m_checkedFormat = D3DFMT_UNKNOWN;   // the scene format CheckDeviceFormat last accepted on m_device

    IDirect3DVertexShader9 *m_vertexShader = nullptr;
    IDirect3DPixelShader9 *m_edgesShader = nullptr;
    IDirect3DPixelShader9 *m_weightsShader = nullptr;
    IDirect3DPixelShader9 *m_blendShader = nullptr;
    IDirect3DPixelShader9 *m_copyShader = nullptr;
    IDirect3DVertexDeclaration9 *m_declaration = nullptr;

    // DEFAULT pool
    IDirect3DTexture9 *m_areaTexture = nullptr;
    IDirect3DTexture9 *m_searchTexture = nullptr;
    IDirect3DTexture9 *m_edgeTexture = nullptr;
    IDirect3DTexture9 *m_weightTexture = nullptr;
    UINT m_width = 0, m_height = 0;   // the size of m_edgeTexture / m_weightTexture

    std::vector<uint32_t> m_areaWords, m_searchWords;   // the generated textures as made (the CPU copy kept over a Reset)
    Output m_output = OutputBlend;
    TestSwitches m_switches;
    Statistics m_statistics;
};
}

#endif
