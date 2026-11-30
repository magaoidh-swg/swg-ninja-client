// AsynchronousLoaderBindings.h -- the asynchronous loader in the client: its install by Game::install, the fetch / release functions of the lists
// that bind an extension, and the seams of the libraries that ask the loader (they cannot link it).
#ifndef SWG_CLIENT_GAME_CORE_ASYNCHRONOUSLOADERBINDINGS_H
#define SWG_CLIENT_GAME_CORE_ASYNCHRONOUSLOADERBINDINGS_H

#include <string>

namespace AsynchronousLoaderBindings
{
    // the seams of the libraries above to the real AsynchronousLoader (idempotent; before the loader is installed they answer "not enabled")
    void bindHooks();
    // install with the data file of the shader capability and bind the seven extensions
    void install(int shaderCapability);
    // "misc/asynchronous_loader_data_%d.iff" of the shader capability
    std::string getDataFileName(int shaderCapability);

    // the assign functions of the graphics lists (reconstructed here; TextureList's is the graphics library's own body since the final
    // integration, which links the loader library)
    void assignVertexShaderFunctions();
    void assignPixelShaderProgramFunctions();
    void assignShaderEffectListFunctions();
    void assignShaderTemplateListFunctions();
    void assignPaletteArgbListFunctions();
}

#endif
