// CuiLayerRenderer.h -- the batching vertex writer behind CuiLayer::EngineCanvas (userInterface "CuiLayerRenderer" profile section).
//
// Every drawn primitive is appended to a DynamicVertexBuffer (format 0x110b: position, transformed (ooz), colour 0, one 2d texture coordinate
// set).  A batch ends when the shader changes, the vertex kind changes, or the buffer is full; ending a batch is: unlock(count), setStaticShader
// (shader->prepareToView()), setVertexBuffer, draw*List.  Only the quad batch (kind 1) is reconstructed; line (3) and triangle (5) batches are
// UNIMPLEMENTED (the pages the client opens at start-up draw nothing but quads).
#ifndef SWG_CLIENT_USERINTERFACE_CUILAYERRENDERER_H
#define SWG_CLIENT_USERINTERFACE_CUILAYERRENDERER_H

#include "UITypes.h"

class Shader;
struct UILine;
struct UITriangle;

namespace CuiLayerRenderer
{
    void install();                  // creates the dynamic vertex buffer once graphics is up
    void remove();
    bool isInstalled();

    // Draws are batched: the quad corners are written in the order 0, 1, 3, 2 so a quad list draws them
    // as two triangles; z and ooz are 1.0 and x / y get the -0.5 texel-centre offset.
    void addQuad(Shader *shader, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const float argb[4]);
    void addQuad(Shader *shader, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const UIColor colors[4]);
    // `count` lines (two vertices each, line list), one colour (argb in 0..1); a line batch ends after 500 vertices
    void addLines(Shader *shader, int count, const UILine *lines, const UILine *uvs, const float argb[4]);
    // the same with one colour per vertex (two per line: `vertexArgb` holds 2 * count argb quadruples, each 0..1) -- the lines of UIEllipse's line mode
    void addColoredLines(Shader *shader, int count, const UILine *lines, const UILine *uvs, const float *vertexArgb);
    // the packing: each of the four floats (alpha, red, green, blue) times 255.0, truncated, the first in the high byte; no masking, no clamping
    unsigned int packVertexColor(const float argb[4]);
    // `count` triangles (triangle list), one colour (argb in 0..1)
    void addTriangles(Shader *shader, int count, const UITriangle *triangles, const UITriangle *uvs, const float argb[4]);
    void flush();
    // statistics for tests: quads handed to addQuad and draw calls issued by flush since install()
    unsigned long quadCount();
    unsigned long drawCallCount();
    void releaseShader(Shader *shader);   // flush when `shader` is the batch's shader
}

#endif
