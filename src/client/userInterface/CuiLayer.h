// CuiLayer.h -- the bridge between the UI library (src/client/ui) and the engine: the canvases that draw through clientGraphics, the factories the
// UIManager asks for canvases and strings, and the install / remove pair.
//
//   CuiLayer::install (profiler scope "CuiLayer", CuiLayerRenderer::install, debug flags ClientUserInterface/{strings, canvases})
//   CuiLayer::remove (CuiLayerRenderer::remove)
//   TextureCanvas  vtable, 0xc4 bytes:  +9c std::string shader name  +a8 std::string texture name  +b4 Shader *  +b8 loaded
//                      bc / +c0 the two globals copied on every use.  ctor, dtor, load
//                      unload, texture-name setter (Reload, slot 48), the shader / texture loader.
//   EngineCanvas  vtable, 0xa8 bytes (UICanvas + source-scale pair kept at +9c / +a0 (1,1) and a flag at +a4); constructor inline.
//                      Primitives: RenderQuad / (colours), RenderLines, RenderLineStrip, RenderTriangles.
//   TextureCanvasFactory vtable (createCanvas), StringFactory vtable (GetLocalizedString).
#ifndef SWG_CLIENT_USERINTERFACE_CUILAYER_H
#define SWG_CLIENT_USERINTERFACE_CUILAYER_H

#include "UICanvas.h"
#include "UIManager.h"

#include <string>

class Shader;
class Texture;
class UICursor;

namespace CuiLayer
{
    void install();
    void remove();

    // EngineCanvas::RenderLines' clip: Cohen-Sutherland of the line (x1, y1) - (x2, y2) against the clipping rectangle (its ints compared as floats); the ends are
    // moved onto the rectangle's edges, false when the line is entirely outside.  Outcodes: 1 above the top, 2 below the bottom, 4 right of the right edge, 8 left of the left edge.
    bool clipLine(float &x1, float &y1, float &x2, float &y2, const UIRect &clip);

    // Canvas that stands for one shader + texture pair; it is the SOURCE of every Blt / RenderQuad that draws an image.
    class TextureCanvas : public UICanvas
    {
    public:
        TextureCanvas(const std::string &shaderName, const std::string &textureName);
        virtual UIBaseObject *Clone() const;
        virtual void GetSize(UISize &out) const;                                          // slot 33: loads the texture first
        virtual long GetWidth() const;
        virtual long GetHeight() const;
        virtual void Reload(const UINarrowString &newTextureName);

        Shader *GetShader();                       // loads on demand; null when the shader template does not exist
        void Load();
        void Unload();
        bool IsLoaded() const { return mLoaded; }
        const std::string &GetShaderName() const { return mShaderName; }
        const std::string &GetTextureName() const { return mTextureName; }

        // two process-wide values every use stamps into the canvas (the time and frame CuiManager::update compares to age unused textures out)
        static void SetUseStamp(float time, int frame);
        float GetStampTime() const { return mStampTime; }
        int GetStampFrame() const { return mStampFrame; }
        static void SetLogging(bool enabled);       // debug flag ClientUserInterface/canvases

        // Improvement ([ClientImprovements] smoothPlay; no original counterpart): the held read-ahead of a canvas's texture file.  The client sets
        // the two functions when smoothPlay is on (TreeFile::readAheadHeld / dropHeldReadAhead on the file workers); without them (the default, and
        // smoothPlay off) nothing below does anything and every canvas behaves like the original one.  A canvas marked with SetReadAhead(true) has its texture file read
        // ahead now when it is not loaded, and again each time it gives its texture back (Unload: the sweep of CuiManager::update after 10 s
        // unused), so that its next first draw takes the bytes instead of reading and inflating the file on the main thread.  The file and the texture
        // made from it are the same; only the time of the read moves.  SetReadAhead(false) forgets the held bytes.
        typedef bool (*ReadAheadFunction)(const char *fileName);
        typedef void (*DropReadAheadFunction)(const char *fileName);
        static void SetReadAheadFunctions(ReadAheadFunction readAhead, DropReadAheadFunction drop);
        static bool IsReadAheadOn();
        void SetReadAhead(bool enabled);
        bool GetReadAhead() const { return mReadAhead; }

    protected:
        virtual ~TextureCanvas();

    private:
        Shader *loadShader(UISize &size);
        std::string mShaderName;                   // +9c
        std::string mTextureName;                  // +a8
        Shader *mShader;                           // +b4
        bool mLoaded;                              // +b8
        float mStampTime;                          // bc  (CuiManager::update stores the time here: compares it with 10.0)
        int mStampFrame;                           // +c0  (the frame number: compared with 300)
        bool mReadAhead;                           // improvement (no original member): SetReadAhead
    };

    // The destination canvas: draws the UI onto the back buffer through CuiLayerRenderer.
    class EngineCanvas : public UICanvas
    {
    public:
        EngineCanvas();
        virtual UIBaseObject *Clone() const { return nullptr; }
        virtual void RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4]);
        virtual void RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const UIColor colors[4]);
        virtual void RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UIFloatPoint *uvs, const UIColor *colors);
        virtual void RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UILine *uvs);
        virtual void RenderLineStrip(const UICanvas *src, int pointCount, const UIFloatPoint *points);
        virtual void RenderTriangles(const UICanvas *src, int triangleCount, const UITriangle *tris, const UITriangle *uvs);
        virtual void Flush();                                                                                                              // CuiLayerRenderer::flush
        virtual void EndRendering();
    protected:
        virtual ~EngineCanvas() {}
    };

    // the mouse cursor of the UI (vtable, 0x14 bytes: +4 UICursor * (attached)  +8 the Texture given to the device  +c the blank
    // texture "texture/ui_cursor_blank.dds"  +10 bool the device cursor is shown (true)).  UIManager::Render calls render every frame.
    //   hardware cursor (Graphics::getHardwareMouseCursorEnabled): the MAIN texture of the cursor's image canvas goes to
    //     Graphics::setMouseCursor(texture, hot spot) when it changed (or after a device reset / a window activation / alwaysSetMouseCursor), and
    //     Graphics::showMouseCursor(cursor found) when the shown state changed; no cursor: the blank texture, hidden
    //   software cursor: the cursor's image is drawn at the mouse position minus the hot spot (UICursor::Render)
    class CursorInterface : public UICursorInterface
    {
    public:
        CursorInterface();
        virtual ~CursorInterface();
        virtual void render(UITime time, UICursor *cursor, UICanvas &canvas, const UIPoint &mouse);
        // ConfigClientUserInterface::getAlwaysSetMouseCursor (the cui settings live above this library: the application binds it)
        static void setAlwaysSetMouseCursorQuery(bool (*query)());
        UICursor *getCursor() const { return m_cursor; }

    private:
        CursorInterface(const CursorInterface &);
        CursorInterface &operator=(const CursorInterface &);
        void setCursor(UICursor *cursor);
        UICursor *m_cursor;
        const Texture *m_texture;
        const Texture *m_blankTexture;
        bool m_shown;
    };

    class TextureCanvasFactory : public UICanvasFactory
    {
    public:
        virtual UICanvas *createCanvas(const UINarrowString &canvasNamespace, const UINarrowString &name);
        ~TextureCanvasFactory() {}
    };

    // "@table:key" (and whitespace separated runs of text and references) -> localized text through LocalizationManager.
    class StringFactory : public UILocalizedStringFactory
    {
    public:
        virtual bool GetLocalizedString(const UIString &key, UIString &out);
    };
}

#endif
