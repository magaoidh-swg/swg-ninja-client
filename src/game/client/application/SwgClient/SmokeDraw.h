// one real textured primitive through the whole render pipeline (--smoke)
// SmokeDraw.h
//
// The smoke run proves the render pipeline end to end on the real device: a real StaticShader template (shader/2d_texture.sht, loaded from the TRE archives by the
// reconstructed shader system and compiled by the plugin: vertex program + pixel program), a real texture (texture/grey.dds, a uniform DXT1 image), a
// ShaderPrimitive added to the ShaderPrimitiveSorter by a Camera::renderScene (pushCell / add / popCell -> setStaticShader pass sequence -> prepareToDraw / draw),
// and the back buffer read back (Graphics::screenShot writes a TGA of the lockable back buffer) and compared with the colour the texture decodes to.
#ifndef SWG_CLIENT_APPLICATION_SMOKEDRAW_H
#define SWG_CLIENT_APPLICATION_SMOKEDRAW_H

#include <string>

class TreeFile;

namespace SmokeDraw
{
    // Loads the shader and the texture. false (and a log line) when something is missing.
    bool prepare(const TreeFile &vfs);

    // Draws the primitive: call between Graphics::clearViewport and Graphics::endScene of the frame.
    void drawFrame();

    // Reads the back buffer (before Graphics::present) and checks the pixels of the primitive; `scratchPrefix` is a file name prefix for the screenshot.
    // true when the primitive's pixels have the colour of the texture and the pixel outside the primitive still has the clear colour.
    bool verify(const std::string &scratchPrefix, unsigned clearArgb);

    void shutdown();

    // The primitive's rectangle on the back buffer and the pixel just outside it (verify() looks at their centres)
    struct Layout { int x, y, width, height; };
    Layout layout();
}

#endif
