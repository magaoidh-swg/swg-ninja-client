// SwooshAppearance.h -- the Appearance of a weapon swoosh / blade trail (.swh): a ring of position samples of one or two points that move through the world.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_SWOOSHAPPEARANCE_H
#define SWG_CLIENT_PARTICLE_RUNTIME_SWOOSHAPPEARANCE_H

#include "Appearance.h"
#include "AudioTypes.h"
#include "BoxExtent.h"
#include "Colors.h"
#include "DynamicVertexBuffer.h"
#include "ShaderPrimitive.h"
#include "CrcString.h"
#include "MemoryBlockManagedObject.h"
#include "CrcStrings.h"
#include "SwooshAppearanceTemplate.h"
#include "Vector.h"
#include "Watcher.h"

class Camera;
class Object;
class Shader;
namespace DPVS { class Object; }

class SwooshAppearance : public Appearance
{
public:
    friend struct ParticleTestAccess;

    static void install();                                                    // the template's factory (the original's classes install nothing else)
    static void setGlobalColorModifier(const VectorArgb &color);
    static const VectorArgb &getGlobalColorModifier();

    explicit SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate);
    SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Object *referenceObject);
    SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Appearance *appearance, const CrcString &hardpoint);
    SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Appearance *appearance, const CrcString &startHardpoint,
                     const CrcString &endHardpoint);
    virtual ~SwooshAppearance();                                               // slot 0

    virtual void *asSwooshAppearance();
    virtual const void *asSwooshAppearance() const;
    static SwooshAppearance *asSwooshAppearance(Appearance *appearance);
    static const SwooshAppearance *asSwooshAppearance(const Appearance *appearance);

    virtual const Sphere *getSphere() const;
    virtual const Extent *getExtent() const;
    virtual float alter(float deltaTime);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void render() const;

    void restart();
    void setUnBounded(bool unBounded);
    void setColorModifier(const VectorArgb &color) { m_colorModifier = color; }
    void setWidth(float width) { m_width = width; }
    void kill();
    void setAllowAutoDelete(bool allow) { m_allowAutoDelete = allow; }
    void setReferenceObject(Object *referenceObject);

    // the alpha the draw gives the sample at `percent` for a fade mode
    static float calculateFadeAlpha(float alpha, float percent, SwooshAppearanceTemplate::FadeAlpha mode);

    float getAge() const { return m_age; }
    unsigned getSampleCount() const { return m_sampleCount; }
    bool  isVisible() const { return m_visible; }
    float getAlpha() const { return m_alpha; }
    const BoxExtent &getBoxExtent() const { return m_extent; }
    const SwooshAppearanceTemplate *getSwooshAppearanceTemplate() const { return m_swooshAppearanceTemplate; }

    // SwooshAppearance::LocalShaderPrimitive: +4 const SwooshAppearance &  +8 DynamicVertexBuffer (position | color0 | one 2d texture
    // set, format 0x1109, 0x20 bytes)   +0x28 camera   +0x2c object   +0x30 const Shader *   +0x34 float depth squared sort key.
    //   vertex buffer format constructor deleting destructor / destructor alter prepareToView
    //   getPosition_w getDepthSquaredSortKey getVertexBufferSortKey prepareToDraw (= SwooshAppearance, the quad
    //   fill) draw (no culling, drawQuadList, the previous cull mode again)
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();
        explicit LocalShaderPrimitive(const SwooshAppearance &swooshAppearance);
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

        const SwooshAppearance     &m_swooshAppearance;          // +4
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
    // the position of a spline sub quad edge between `top` and `bottom` for a taper mode
    static void getTaperGeometry(float percent, SwooshAppearanceTemplate::TaperGeometry taperGeometry, const Vector &top, const Vector &bottom, Vector &result);

protected:
    virtual bool realIsAlive() const;
    virtual DPVS::Object *getDpvsObject() const;

private:
    SwooshAppearance(const SwooshAppearance &);
    SwooshAppearance &operator=(const SwooshAppearance &);

    struct Position
    {
        Position() : m_valid(true), m_next(0), m_top(0.0f, 0.0f, 0.0f), m_middle(0.0f, 0.0f, 0.0f), m_bottom(0.0f, 0.0f, 0.0f) {}
        bool     m_valid;       // +0
        unsigned m_next;        // +4
        Vector   m_top;         // +8
        Vector   m_middle;      // +0x14
        Vector   m_bottom;      // +0x20
    };

    void initialize(int mode);                                                 // the part the four constructors share
    void addSamples(const Vector &top, const Vector &bottom);
    void addSamples(const Vector &point);
    bool isSinglePointMode() const { return m_mode == 1 || m_mode == 2; }
    unsigned getSampleIndex(unsigned k) const;
    void createEndObjects();
    Object *createChildObject(const std::string &path);

    const SwooshAppearanceTemplate        *m_swooshAppearanceTemplate;         // +0x54
    LocalShaderPrimitive                  *m_localShaderPrimitive;             // +0x58
    float                                  m_age;                              // +0x5c
    BoxExtent                              m_extent;                           // +0x60
    int                                    m_accumulatedSmallerRadiusChanges;  // +0x94
    bool                                   m_unBounded;                        // +0x98
    DPVS::Object                          *m_dpvsObject;                       // +0x9c
    Position                              *m_positions;                        // +0xa0
    unsigned                               m_head;                             // +0xa4
    Watcher<MemoryBlockManagedObject>      m_startObject;                      // +0xa8
    Watcher<MemoryBlockManagedObject>      m_endObject;                        // +0xb0
    bool                                   m_alteredOnce;                      // +0xb8
    SoundId                                m_soundId;                          // +0xbc
    VectorArgb                             m_colorModifier;                    // +0x2c8
    float                                  m_scroll;                           // +0x2d8
    unsigned                               m_sampleCount;                      // +0x2dc
    int                                    m_textureFrame;                     // +0x2e0 (the start frame of the swoosh texture, 0)
    float                                  m_width;                            // +0x2e4
    unsigned                               m_stopIndex;                        // +0x2e8
    PersistentCrcString                    m_startHardpoint;                   // +0x2ec
    PersistentCrcString                    m_endHardpoint;                     // +0x2fc
    Watcher<Object>                        m_referenceObject;                  // +0x30c
    Appearance                            *m_hardpointAppearance;              // +0x314
    bool                                   m_allowAutoDelete;                  // +0x318
    float                                  m_speed;                            // +0x31c
    mutable bool                           m_visible;                          // +0x320
    float                                  m_alpha;                            // +0x324
    float                                  m_deltaTime;                        // +0x328
    float                                  m_sampleInterval;                   // +0x32c
    float                                  m_sampleTimer;                      // +0x330
    bool                                   m_active;                           // +0x334
    unsigned                               m_maxPositions;                     // +0x338
    unsigned                               m_validSampleCount;                 // +0x33c
    int                                    m_mode;                             // +0x340
};

#endif
