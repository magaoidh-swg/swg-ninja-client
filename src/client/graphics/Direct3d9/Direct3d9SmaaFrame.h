// Direct3d9SmaaFrame.h -- [ClientImprovements] smaa (or aa=smaa) in the plugin's frame: the SMAA 1x pass (Direct3d9Smaa.h) as the scene target's post pass
// (improvement, no counterpart in the original).
//
// The key makes the scene target active with its `post` field (Scene::settingsFor): at renderScale 100 in the Lite mode -- nothing is redirected, the game
// draws the scene into the back buffer as before, and at the marker (or the flush of a frame without it) the back buffer is copied into the scene colour;
// at another renderScale (or with a test switch's Full mode) the scene is the scene target's own image.  Inside the composite (resolve -> post pass -> copy
// or filter) the post pass runs SMAA on the single sampled scene:
//   * the scene of the back buffer's size and format (Lite, forced 100 %): straight into the composite's destination, the back buffer; the copy is skipped
//   * another size (renderScale): into the scene target's scratch(0), a texture of the scene's size and format, which the scale filter then reads (the
//     order: SMAA at the scene's resolution, then the filter)
// and names its whole documented state list (Smaa::kRenderStates, kSamplerStates of stages 0 .. 3, the stages' textures, both programs, the declaration
// and stream 0, render target 0 / depth-stencil / viewport / scissor rectangle) in the scene target's Touched, so the scene target's handBack() puts the
// device back to what the plugin's caches say after EVERY run() call, whatever it returned (a failed first run has drawn its self-check).  A run that drew
// nothing gives the scene back unchanged (Full: the copy / filter reads the scene; Lite: the scene's copy is copied back into the back buffer).
//
// Once per frame: in Full mode a second composite in a frame (a back buffer read before the marker, then more scene) reads the scene image
// again, which SMAA never writes, so SMAA runs again and every pixel of the frame is anti-aliased once.  In the Lite mode the scene image IS the back buffer:
// a second composite in the same BeginScene / EndScene pair would anti-alias the pixels the first one wrote again, so it is left out (counted, one line).
//
// Refusals, each one log line and nothing drawn:
//   * msaa 2 or more on this device (Direct3D 9 cannot read the samples): asked at every create of the scene target, after the
//     device's sample count fallback (Scene::samplesInUse() >= 2); the post pass is not registered, so the composite is exactly msaa's.
//   * a capability the device lacks (the pass's capabilitiesFit on the plugin's caps, at device creation, before the scene target makes anything): the
//     scene target is told (Scene::withoutPost) and is off when nothing else asks for it, so the frame is exactly the frame without the key.
//   * the search decode self-check or the set-up of the first run on the device: unavailable for that device; the post pass passes the scene through.
// A failure that is not a verdict on the device (a texture that could not be made again after a Reset, a new scene format the device does not sample, a
// pass not drawn) fails that frame's run only; the next frame tries again (logged once per new reason).
//
// Lifecycle: a client of the scene target -- release() frees the pass's DEFAULT objects before the scene target's own, before every Reset /
// ResetEx and on the lost and hung paths (deviceLostHandlers); the next run makes them again at the scene's size (a resize is a Reset with a new back
// buffer).  removeDevice() destroys the programs and the declaration too.
//
// With the key off (or enabled=0) nothing here is called but a bool test: no object, no line, no Direct3D call.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SMAAFRAME_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SMAAFRAME_H

namespace Direct3d9
{
    namespace SmaaFrame
    {
        // installDevice, after the device is made (before the render target support and the scene target's objects): with smaa asked, the capability
        // check on the plugin's caps (no Direct3D call), then registered with the scene target as a client, or refused (Scene::withoutPost), logged
        void deviceCreated();
        // removeDevice, before the scene target's release: every object of the pass, the summary line (nothing when smaa was never asked), unregistered
        void removeDevice();
    }
}

#endif
