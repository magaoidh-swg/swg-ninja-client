// GlApiSlots.inc -- the Gl_api slot table of the 2005 client and its graphics plugins (s205_r.dll, s206_r.dll, s207_r.dll).
//
// X-macro, single source of truth for the Gl_api struct (GraphicsApi.h) and the per-slot "UNIMPLEMENTED" stubs in the
// plugin DLL.
//
//   GL_API_SLOT(index, returnType, name, (args), evidence)
//
// index    slot number; byte offset in the table is index*4 (32-bit pointers); all slots are __cdecl.
// name     the Gl_api member name; the table has 104 slots.
// evidence V = verified: the body in s207_r.dll does what the name says (D3D9 vtable index / render state id / trivial
//              getter / draw primitive type) AND the exe wrapper's argument count matches;
//          O = order + argument count only (body is a thin forwarder into non-D3D plugin code);
//          S = verified no-op stub in the original (a bare "ret");
//          N = the original leaves the slot NULL (it is never set by install); the exe wrapper exists but the call would crash.
// Opaque engine types are forward-declared.
//
// Do NOT reorder: the order IS the ABI.

// ---- life cycle ----------------------------------------------------------------------------------------------------
GL_API_SLOT(  0, bool,  verify, (void), V)                                           // set by GetApi; returns true
GL_API_SLOT(  1, bool,  install, (Gl_install *glInstall), V)                         // set by GetApi; fills slots 2..103
GL_API_SLOT(  2, void,  remove, (void), V)
GL_API_SLOT(  3, void,  displayModeChanged, (void), V)                               // sets the "display mode changed" flag
GL_API_SLOT(  4, int,   getShaderCapability, (void), V)                              // (major<<8)|minor: 0x200, 0x104 or 0x101
GL_API_SLOT(  5, bool,  requiresVertexAndPixelShaders, (void), V)
GL_API_SLOT(  6, void,  getOtherAdapterRects, (StlportRectVector &rects), V)         // stdvector<RECT>::fwd (STLport layout)
GL_API_SLOT(  7, int,   getVideoMemoryInMegabytes, (void), V)
GL_API_SLOT(  8, void,  flushResources, (bool fullReset), V)
GL_API_SLOT(  9, bool,  isGdiVisible, (void), V)
GL_API_SLOT( 10, bool,  wasDeviceReset, (void), V)
GL_API_SLOT( 11, void,  addDeviceLostCallback, (GlCallbackFunction callbackFunction), V)
GL_API_SLOT( 12, void,  removeDeviceLostCallback, (GlCallbackFunction callbackFunction), V)
GL_API_SLOT( 13, void,  addDeviceRestoredCallback, (GlCallbackFunction callbackFunction), V)
GL_API_SLOT( 14, void,  removeDeviceRestoredCallback, (GlCallbackFunction callbackFunction), V)
// ---- capability queries (D3DCAPS9 bit tests) -----------------------------------------------------------------------
GL_API_SLOT( 15, bool,  supportsMipmappedCubeMaps, (void), V)                        // CubeTextureFilterCaps & 0x30000
GL_API_SLOT( 16, bool,  supportsScissorRect, (void), V)                              // RasterCaps & D3DPRASTERCAPS_SCISSORTEST
GL_API_SLOT( 17, bool,  supportsHardwareMouseCursor, (void), V)                      // CursorCaps & D3DCURSORCAPS_COLOR (exe null-checks it)
GL_API_SLOT( 18, bool,  supportsTwoSidedStencil, (void), V)                          // StencilCaps & D3DSTENCILCAPS_TWOSIDED
GL_API_SLOT( 19, bool,  supportsStreamOffsets, (void), V)                            // DevCaps2 & D3DDEVCAPS2_STREAMOFFSET
// ---- display / frame state -----------------------------------------------------------------------------------------
GL_API_SLOT( 20, void,  setBrightnessContrastGamma, (float brightness, float contrast, float gamma), V) // SetGammaRamp
GL_API_SLOT( 21, void,  resize, (int newWidth, int newHeight), V)                    // device Reset
GL_API_SLOT( 22, void,  setWindowedMode, (bool windowed), V)
GL_API_SLOT( 23, void,  setFillMode, (GlFillMode newFillMode), V)                    // D3DRS_FILLMODE
GL_API_SLOT( 24, void,  setCullMode, (GlCullMode newCullMode), V)                    // D3DRS_CULLMODE
GL_API_SLOT( 25, void,  setPointSize, (float size), V)                               // D3DRS_POINTSIZE
GL_API_SLOT( 26, void,  setPointSizeMax, (float size), V)                            // D3DRS_POINTSIZE_MAX
GL_API_SLOT( 27, void,  setPointSizeMin, (float size), V)                            // D3DRS_POINTSIZE_MIN
GL_API_SLOT( 28, void,  setPointScaleEnable, (bool enable), V)                       // D3DRS_POINTSCALEENABLE
GL_API_SLOT( 29, void,  setPointScaleFactor, (float a, float b, float c), V)         // D3DRS_POINTSCALE_A/B/C
GL_API_SLOT( 30, void,  setPointSpriteEnable, (bool enable), V)                      // D3DRS_POINTSPRITEENABLE
GL_API_SLOT( 31, void,  clearViewport, (bool clearColor, uint32_t colorValue, bool clearDepth, float depthValue, bool clearStencil, uint32_t stencilValue), V)
GL_API_SLOT( 32, void,  update, (float elapsedTime), O)
GL_API_SLOT( 33, void,  beginScene, (void), V)
GL_API_SLOT( 34, void,  endScene, (void), V)
GL_API_SLOT( 35, bool,  present, (void), V)                                          // false = device lost/reset, skip frame
GL_API_SLOT( 36, bool,  presentToWindow, (HWND window, int width, int height), V)
GL_API_SLOT( 37, void,  setRenderTarget, (Texture *texture, int cubeFace, int mipmapLevel), O)
GL_API_SLOT( 38, bool,  copyRenderTargetToNonRenderTargetTexture, (void), O)
GL_API_SLOT( 39, bool,  screenShot, (GlScreenShotFormat format, int quality, const char *fileName), O)
// ---- shaders -------------------------------------------------------------------------------------------------------
GL_API_SLOT( 40, ShaderImplementationGraphicsData *, createShaderImplementationGraphicsData, (const ShaderImplementation &shaderImplementation), O)
GL_API_SLOT( 41, StaticShaderGraphicsData *, createStaticShaderGraphicsData, (const StaticShader &shader), O)
GL_API_SLOT( 42, void,  setBadVertexShaderStaticShader, (const StaticShader *shader), V)
GL_API_SLOT( 43, void,  setStaticShader, (const StaticShader &shader, int pass), O)
// ---- mouse cursor --------------------------------------------------------------------------------------------------
GL_API_SLOT( 44, bool,  setMouseCursor, (const Texture &mouseCursorTexture, int hotSpotX, int hotSpotY), V)   // IDirect3DDevice9::SetCursorProperties
GL_API_SLOT( 45, bool,  showMouseCursor, (bool cursorVisible), V)                    // IDirect3DDevice9::ShowCursor if foreground
// ---- transforms / state --------------------------------------------------------------------------------------------
GL_API_SLOT( 46, void,  setViewport, (int x, int y, int width, int height, float minZ, float maxZ), V)
GL_API_SLOT( 47, void,  setScissorRect, (bool enabled, int x, int y, int width, int height), V)
GL_API_SLOT( 48, void,  setWorldToCameraTransform, (const Transform &transform, const Vector &cameraPosition), O)
GL_API_SLOT( 49, void,  setProjectionMatrix, (const GlMatrix4x4 &projectionMatrix), O)
GL_API_SLOT( 50, void,  setFog, (bool enabled, float density, const PackedArgb &color), V)
GL_API_SLOT( 51, void,  setObjectToWorldTransformAndScale, (const Transform &objectToWorld, const Vector &scale), O)
GL_API_SLOT( 52, void,  setGlobalTexture, (Tag tag, const Texture &texture), O)
GL_API_SLOT( 53, void,  releaseAllGlobalTextures, (void), O)
GL_API_SLOT( 54, void,  setTextureTransform, (int stage, bool enabled, int dimension, bool projected, const float *transform), S)   // bare ret in s205/s206/s207
GL_API_SLOT( 55, void,  setVertexShaderUserConstants, (int index, float c0, float c1, float c2, float c3), O)
GL_API_SLOT( 56, void,  setPixelShaderUserConstants, (const VectorRgba *constants, int count), O)
GL_API_SLOT( 57, void,  setAlphaFadeOpacity, (bool enabled, float opacity), V)
GL_API_SLOT( 58, void,  setLights, (const StlportLightVector &lightList), O)
// ---- vertex / index buffers / textures / shader programs ---------------------------------------------------------------
GL_API_SLOT( 59, StaticVertexBufferGraphicsData *,  createStaticVertexBufferData, (const StaticVertexBuffer &vertexBuffer), O)
GL_API_SLOT( 60, DynamicVertexBufferGraphicsData *, createDynamicVertexBufferData, (const DynamicVertexBuffer &vertexBuffer), O)
GL_API_SLOT( 61, VertexBufferVectorGraphicsData *,  createVertexBufferVectorData, (const VertexBufferVector &vertexBufferVector), O)
GL_API_SLOT( 62, void,  setVertexBuffer, (const HardwareVertexBuffer &vertexBuffer), V)         // SetStreamSource / SetVertexDeclaration
GL_API_SLOT( 63, void,  setVertexBufferVector, (const VertexBufferVector &vertexBufferVector), V)
GL_API_SLOT( 64, StaticIndexBufferGraphicsData *,   createStaticIndexBufferData, (const StaticIndexBuffer &indexBuffer), O)
GL_API_SLOT( 65, DynamicIndexBufferGraphicsData *,  createDynamicIndexBufferData, (void), O)
GL_API_SLOT( 66, void,  setIndexBuffer, (const HardwareIndexBuffer &indexBuffer), V)             // IDirect3DDevice9::SetIndices
GL_API_SLOT( 67, void,  setDynamicIndexBufferSize, (int numberOfIndices), N)         // NULL in all three original DLLs
GL_API_SLOT( 68, void,  getOneToOneUVMapping, (int textureWidth, int textureHeight, float &u0, float &v0, float &u1, float &v1), V)
GL_API_SLOT( 69, TextureGraphicsData *, createTextureData, (const Texture &texture, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats), O)
GL_API_SLOT( 70, ShaderImplementationPassVertexShaderGraphicsData *,       createVertexShaderData, (const ShaderImplementationPassVertexShader &vertexShader), O)
GL_API_SLOT( 71, ShaderImplementationPassPixelShaderProgramGraphicsData *, createPixelShaderProgramData, (const ShaderImplementationPassPixelShaderProgram &pixelShaderProgram), O)
// ---- draw (D3DPRIMITIVETYPE verified from the DrawPrimitive/DrawIndexedPrimitive pushes) ---------------------------------
GL_API_SLOT( 72, void,  drawPointList, (void), V)
GL_API_SLOT( 73, void,  drawLineList, (void), V)
GL_API_SLOT( 74, void,  drawLineStrip, (void), V)
GL_API_SLOT( 75, void,  drawTriangleList, (void), V)
GL_API_SLOT( 76, void,  drawTriangleStrip, (void), V)
GL_API_SLOT( 77, void,  drawTriangleFan, (void), V)
GL_API_SLOT( 78, void,  drawQuadList, (void), V)                                     // DrawIndexedPrimitive(TRIANGLELIST)
GL_API_SLOT( 79, void,  drawIndexedPointList, (void), V)
GL_API_SLOT( 80, void,  drawIndexedLineList, (void), V)
GL_API_SLOT( 81, void,  drawIndexedLineStrip, (void), V)
GL_API_SLOT( 82, void,  drawIndexedTriangleList, (void), V)
GL_API_SLOT( 83, void,  drawIndexedTriangleStrip, (void), V)
GL_API_SLOT( 84, void,  drawIndexedTriangleFan, (void), V)
GL_API_SLOT( 85, void,  drawPartialPointList, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 86, void,  drawPartialLineList, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 87, void,  drawPartialLineStrip, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 88, void,  drawPartialTriangleList, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 89, void,  drawPartialTriangleStrip, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 90, void,  drawPartialTriangleFan, (int startVertex, int primitiveCount), V)
GL_API_SLOT( 91, void,  drawPartialIndexedPointList, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 92, void,  drawPartialIndexedLineList, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 93, void,  drawPartialIndexedLineStrip, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 94, void,  drawPartialIndexedTriangleList, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 95, void,  drawPartialIndexedTriangleStrip, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 96, void,  drawPartialIndexedTriangleFan, (int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount), V)
GL_API_SLOT( 97, void,  optimizeIndexBuffer, (uint16_t *indices, int numIndices), V)  // "Could not optimize index buffer" warning
GL_API_SLOT( 98, int,   getMaximumVertexBufferStreamCount, (void), V)
GL_API_SLOT( 99, void,  setBloomEnabled, (bool enabled), O)
// ---- slots 100..103 exist in the DLL table but the 2005 exe never calls them (its table ends at slot 99) -----------------
GL_API_SLOT(100, void,  pixSetMarker, (const wchar_t *markerName), V)                // D3DPERF_SetMarker
GL_API_SLOT(101, void,  pixBeginEvent, (const wchar_t *eventName), V)                // D3DPERF_BeginEvent
GL_API_SLOT(102, void,  pixEndEvent, (const wchar_t *eventName), O)                  // jmp thunk (D3DPERF_EndEvent import)
GL_API_SLOT(103, bool,  writeImage, (const char *file, int width, int height, int pitch, const int *pixelsARGB, bool alphaExtend, Gl_imageFormat imageFormat, const Rectangle2d *subRect), V)
