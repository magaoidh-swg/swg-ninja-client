// Direct3d9SoftShadows.h -- [ClientImprovements] shadowSoftness in the plugin: the game's marker of the stencil shadows' darkening quad, the sampleable scene
// depth and the glue of the soft passes over the plugin's caches (improvement, no counterpart in the original): the marker, the passes at msaa 1, and
// msaa above 1 through RESZ where the adapter offers it.
//
// ShadowVolume::renderShadowAlpha calls the plugin's Recon_ShadowAlpha (ShadowAlphaApi.h) just before it draws its darkening quad, with the quad's packed
// colour and the camera viewport.  The plugin arms the next draw only when the soft shadows are on (deviceCreated: shadowSoftness above 0, msaa 1 or RESZ, a
// sampleable depth-stencil, shader model 3) and the marker's rectangle equals the viewport the plugin holds; drawPrimitive then asks drawPrimitive() right
// after prepareDraw and the scene target's beforeDraw (which turns msaaAlphaToCoverage's switch off for this blended quad), before the device draw: the
// armed draw goes to the soft passes (Direct3d9SoftShadowPasses.h) when it passes their rule, every other stencil-tested fan of two triangles is counted
// (shadowStencilFans).
//
// The scene depth: the scene target (Direct3d9SceneTarget.h) is its one owner.  shadowSoftness above 0 sets the
// target's sampledDepth: at renderScale 100 the target runs in its Lite mode, where only an INTZ texture of the window's size replaces the window's
// depth-stencil for the whole frame; at another scale the scene's own depth is that INTZ texture.  The target makes it at install and after every Reset,
// binds it wherever the game's default depth-stencil would be, and binds the window's back and releases it before every Reset.  sceneDepth() asks the
// target's accessors; the device viewport, the bound depth-stencil and the scissor rectangle the passes need are the target's too.  These soft shadows are
// a client of the target (Scene::Client): their objects go before the target's, and after each create they check the target made the INTZ depth.
//
// msaa above 1: Direct3D 9's only depth resolve is AMD's RESZ.  Where
// the adapter offers it by itself (CheckDeviceFormat(RENDERTARGET, SURFACE, 'RESZ'): AMD's own driver, DXVK reporting AMD -- for example DXVK on an
// AMD integrated GPU), the scene target keeps its multisampled depth-stencil and makes a 1-sample INTZ texture besides it (resolvedDepth), and the passes
// resolve the depth into it at every quad (sample 0 of each pixel; the mask itself is multisampled, so the shadow's own edge keeps its per sample coverage).
// Everywhere else -- no vendor override is ever set -- shadowSoftness with msaa above 1 is refused at device creation with one log line, the frame drawn
// as with softness 0, and the target makes no INTZ texture for it.  Every other refusal (no stencil bits, no shader model 3, no INTZ) drops the target's
// sampled / resolved depth too (Scene::withoutSampledDepth).
//
// With the key at 0 (or enabled=0, or refused) nothing is ever made or armed: every hook below is a bool test or a store, and the plugin makes exactly the
// Direct3D calls it made before.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SOFTSHADOWS_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SOFTSHADOWS_H

#include "Direct3d9SceneSettings.h"

#include <d3d9.h>

namespace Direct3d9
{
    namespace SoftShadowPasses
    {
        struct Depth;
    }

    namespace SoftShadows
    {
        // the marker of the frame's darkening quad, as the game sent it
        struct Marker
        {
            unsigned argb;
            int x0, y0, width, height;
        };

        // the rule of the marker: shadowSoftness above 0 and a non-empty rectangle equal to the viewport the plugin holds
        inline bool markerArms(const SceneSettings &settings, const Marker &quad, int heldX, int heldY, int heldWidth, int heldHeight)
        {
            return settings.shadowSoftness > 0 && quad.width > 0 && quad.height > 0 && quad.x0 == heldX && quad.y0 == heldY && quad.width == heldWidth &&
                   quad.height == heldHeight;
        }

        extern bool active;     // the soft shadows are on for this device (deviceCreated); false: nothing below does anything
        extern bool armed;      // set only by the marker; cleared by the next draw and at beginScene
        extern Marker marker;   // the marker that armed

        // installDevice, after the device is made (before the render target support and the scene target's objects): decides `active`, logs it or the
        // refusal; on, it registers with the scene target as a client; refused, it drops the target's sampledDepth
        void deviceCreated();
        // removeDevice, before the scene target's release: the passes' objects, the summary line (nothing when the soft shadows were never on), the client
        // unregistered
        void removeDevice();

        // the marker (Recon_ShadowAlpha): 1 when it armed the next draw, else 0
        int mark(const Marker &sent);
        // drawPrimitive after prepareDraw, its counters and the scene target's beforeDraw, only while `active`: true when the soft passes drew the armed
        // quad and the game's draw is to be left out; counts the other stencil-tested fans of two triangles.  Disarms.
        bool drawPrimitive(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount);
        // drawIndexedPrimitive: an armed marker never lasts past another draw
        inline void otherDraw() { armed = false; }
        // api_beginScene: a marker without its draw (a lost frame) cannot take a later fan
        inline void beginScene() { armed = false; }

        // ---- the scene depth (the scene target's)
        // the depth the passes sample: the scene target's INTZ depth (multisampled: its depth-stencil and the INTZ texture of the resolve), its size, sample
        // count and scale (null surfaces when it made none)
        SoftShadowPasses::Depth sceneDepth();
        // the passes' objects released (no call when nothing was made); the scene target calls it before its own release (every Reset, remove)
        void release();
    }
}

#endif
