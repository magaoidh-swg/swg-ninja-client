// the marker of the stencil shadows' darkening quad, for [ClientImprovements] shadowSoftness of the Direct3D 9 plugin.
// ShadowAlphaApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin exports one more function, Recon_ShadowAlpha, which the original
// s207_r.dll does not have.  ShadowVolume::renderShadowAlpha calls it through Graphics::shadowAlpha (looked up once per installed plugin; a plugin without
// the export is not called) right before it draws its quad, with the quad's packed colour and the camera viewport the quad covers.  The plugin can neither
// read the quad's colour nor its corners (the vertices go through a write-only dynamic buffer), so the game names them.  The plugin answers 1 when the
// marker armed the quad's draw, else 0 (shadowSoftness 0: always 0, and the quad is drawn as before).
#ifndef SWG_CLIENT_GRAPHICS_SHADOWALPHAAPI_H
#define SWG_CLIENT_GRAPHICS_SHADOWALPHAAPI_H

namespace ShadowAlphaApi
{
    typedef int (__cdecl *ShadowAlphaFunction)(unsigned argb, int x0, int y0, int width, int height);
}

#define SWG_SHADOW_ALPHA_EXPORT "Recon_ShadowAlpha"

#endif
