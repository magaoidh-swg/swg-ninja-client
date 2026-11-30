// LightningAppearance.h -- the Appearance created for a .ltn lightning effect: up to five bolts between two points, each bolt a 100 point curve that is pulled towards a
// pre-generated random shape (LightningBolt) every frame.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGAPPEARANCE_H
#define SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGAPPEARANCE_H

#include "Appearance.h"
#include "AudioTypes.h"
#include "BoxExtent.h"
#include "Colors.h"
#include "DynamicVertexBuffer.h"
#include "ShaderPrimitive.h"
#include "MemoryBlockManagedObject.h"
#include "Vector.h"
#include "Watcher.h"

class Camera;
class Object;
class Shader;
class LightningAppearanceTemplate;
namespace DPVS { class Object; }

class LightningAppearance : public Appearance
{
public:
    friend struct ParticleTestAccess;

    static void install();                                         // LightningManager::install + the template's factory
    static void remove();
    static int  getMaxBoltCount() { return 5; }

    // the colour modifier shared by every lightning appearance
    static void setGlobalColorModifier(const VectorArgb &color);
    static const VectorArgb &getGlobalColorModifier();

    explicit LightningAppearance(const LightningAppearanceTemplate *lightningAppearanceTemplate);
    virtual ~LightningAppearance();                                // slot 0

    virtual void *asLightningAppearance();
    virtual const void *asLightningAppearance() const;
    static LightningAppearance *asLightningAppearance(Appearance *appearance);
    static const LightningAppearance *asLightningAppearance(const Appearance *appearance);

    virtual const Sphere *getSphere() const;
    virtual const Extent *getExtent() const;
    virtual float alter(float deltaTime);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void render() const;

    void setEnabled(bool enabled) { m_enabled = enabled; }
    void setPlayBackRate(float rate) { m_playBackRate = rate; }
    void setPaused(bool paused) { m_paused = paused; }
    void setUnBounded(bool unBounded);
    float getPlayBackRate() const { return m_playBackRate; }
    void setBolt(int index, const Vector &start, const Vector &end);
    void setColorModifier(const VectorArgb &color) { m_colorModifier = color; }
    Vector getAverageStartPosition() const;
    Vector getAverageEndPosition() const;

    int   getBoltCount() const { return m_boltCount; }
    float getAge() const { return m_age; }
    const BoxExtent &getBoxExtent() const { return m_extent; }
    const LightningAppearanceTemplate *getLightningAppearanceTemplate() const { return m_lightningAppearanceTemplate; }
    DPVS::Object *getDpvsObjectForTesting() const { return m_dpvsObject; }

    // LightningAppearance::LocalShaderPrimitive: +4 const LightningAppearance &  +8 DynamicVertexBuffer (position | color0
    // one 2d texture set, format 0x1109, 0x20 bytes)   +0x28 camera   +0x2c object   +0x30 const Shader *   +0x34 float depth squared sort key.
    //   vertex buffer format constructor deleting destructor / destructor alter prepareToView
    //   getPosition_w getDepthSquaredSortKey getVertexBufferSortKey prepareToDraw (= LightningAppearance, the
    //   vertex fill) draw (drawQuadList, unconditional)
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();
        explicit LocalShaderPrimitive(const LightningAppearance &lightningAppearance);
        virtual ~LocalShaderPrimitive();

        virtual float                alter(float time);
        virtual const StaticShader  &prepareToView() const;
        virtual const Vector         getPosition_w() const;
        virtual float                getDepthSquaredSortKey() const;
        virtual int                  getVertexBufferSortKey() const;
        virtual void                 prepareToDraw() const;
        virtual void                 draw() const;

        const DynamicVertexBuffer &getVertexBuffer() const { return m_vertexBuffer; }
        const Shader *getShader() const { return m_shader; }

        const LightningAppearance  &m_lightningAppearance;       // +4
        mutable DynamicVertexBuffer m_vertexBuffer;              // +8
        const Camera              *m_camera;                     // +0x28
        const Object              *m_object;                     // +0x2c
        const Shader              *m_shader;                     // +0x30
        float                      m_depthSquaredSortKey;        // +0x34

    private:
        LocalShaderPrimitive();
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
    };

    void renderGeometry() const;                                                 // fills the vertex buffer of the shader primitive

protected:
    virtual DPVS::Object *getDpvsObject() const;                   // slot 44 (Appearance::addToWorld puts it into the owner's cell)

private:
    LightningAppearance(const LightningAppearance &);
    LightningAppearance &operator=(const LightningAppearance &);

    struct Bolt
    {
        Bolt();
        ~Bolt();

        bool   m_active;                         // +0x000
        bool   m_large;                          // +0x001
        Vector m_offsets[100];                   // +0x004
        Vector m_curve[100];                     // +0x4b4
        int    m_shapeIndex;                     // +0x964
        float  m_shapeTimer;                     // +0x968
        Vector m_start;                          // +0x96c
        Vector m_end;                            // +0x978
        int    m_frame;                          // +0x984
        float  m_frameTimer;                     // +0x988
        Watcher<MemoryBlockManagedObject> m_startObject;   // +0x98c
        Watcher<MemoryBlockManagedObject> m_endObject;     // +0x994
    };

    const LightningAppearanceTemplate *m_lightningAppearanceTemplate;   // +0x54
    LocalShaderPrimitive              *m_localShaderPrimitive;          // +0x58
    float                              m_age;                           // +0x5c
    float                              m_playBackRate;                  // +0x60
    bool                               m_paused;                        // +0x64
    bool                               m_enabled;                       // +0x65
    BoxExtent                          m_extent;                        // +0x68
    int                                m_accumulatedSmallerRadiusChanges;   // +0x9c
    bool                               m_unBounded;                     // +0xa0
    DPVS::Object                      *m_dpvsObject;                    // +0xa4
    mutable Vector                     m_currentCameraPosition_w;       // +0xa8
    Bolt                               m_bolts[5];                      // +0xb4
    int                                m_boltCount;                     // +0x30c0
    bool                               m_alteredOnce;                   // +0x30c4
    SoundId                            m_soundId;                       // +0x30c8
    VectorArgb                         m_colorModifier;                 // +0x32d4
    float                              m_scrollU;                       // +0x32e4
    float                              m_scrollV;                       // +0x32e8
};

#endif
