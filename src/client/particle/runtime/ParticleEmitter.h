// ParticleEmitter.h -- creates, moves and ages the particles of one ParticleEmitterDescription.
//
//
// Object layout (sizeof 0x364 = the element size of the MemoryBlockManager made; the constructor checks the static data)
//    +0x00 ParticleGenerator   (vptr, +4 BoxExtent m_extent_w, +0x38 the parent effect appearance)
//    +0x3c const ParticleEmitterDescription *m_particleEmitterDescription
//    0x40 std::vector<Particle *> *m_particles  (a pooled list in the original)
//    +0x44 std::vector<Watcher<ParticleAttachment> > *m_particleAttachments   (null when the description has no attachments)
//    +0x48 m_lifeTime   +0x4c m_age   +0x50 m_timeElapsed   +0x54 bool m_enabled   +0x55 bool m_frameFirst   +0x56 bool m_frameLast   +0x58 m_newParticles
//    +0x5c LocalShaderPrimitive *   +0x60 Watcher<MemoryBlockManagedObject> m_object (its target is at +0x64)   +0x68 Transform m_previousTransform_o2w
//    +0x98 m_startDelay   +0x9c m_loopCount (-1 loops forever)   +0xa0 m_currentLoop   +0xa4 SoundId m_soundId (0x20c bytes)
//    +0x2b0 sixteen WaveFormControlPointIter, in the order EmitterTranslation X Y Z, EmitterRotation X Y Z, EmitterDistance, EmitterShapeSize,
//           EmitterSpread, ParticleGenerationRate, ParticleEmitSpeed, ParticleInheritVelocityPercent, ParticleClusterCount, ParticleClusterRadius,
//           ParticleLifeTime, ParticleWeight
//    +0x330 m_particleForwardVelocityMaintained   +0x334 m_particleUpVelocityMaintained   +0x338 m_lodPercent   +0x33c m_accumulatedDistance (squared)
//    +0x340 Vector m_currentCameraPosition_w   +0x34c Vector m_averageParticlePosition   +0x358 Vector m_averageParticleVelocity
//
// The members, in the order of the original's functions:
//    memory block manager creation destruction operator new placement new operator delete
//    install setters..a4 (debug text colours, see ParticleEmitterNamespace) constructor
//    destructor removeAllParticles removeAllAttachments loop restart addToCameraScene
//    draw sortParticles drawParticlesQuad (fills the vertex buffer; ParticleEmitterRender.cpp)
//    alter isDeletable hasAliveParticles getParticleCountIncludingAttachments initializeSingleParticle
//    createSingleParticle createSingleParticleMesh createSingleParticleQuad getAgePercent
//    updateExistingParticles updateSingleParticle reflect (an inlined vector helper) calculateRenderOrientationVectors
//    Vector::operator== (helper) removeOldParticles removeOldAttachments createNewParticles frameFirst
//    frameLast getParticle calculateLod setOwner debug drawing (axis / velocity
//    particle orientation: Graphics debug primitives, not reconstructed) addToWorld removeFromWorld getCurrentLoopCount
//    isInfiniteLooping createParticleAttachment
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEMITTER_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEMITTER_H

#include "AudioTypes.h"
#include "DynamicVertexBuffer.h"
#include "MemoryBlockManagedObject.h"
#include "ParticleAttachment.h"
#include "ParticleGenerator.h"
#include "ShaderPrimitive.h"
#include "Transform.h"
#include "Vector.h"
#include "WaveForm.h"
#include "Watcher.h"

#include <cstddef>
#include <string>
#include <vector>

class Particle;
class ParticleAttachment;
class ParticleDescriptionMesh;
class ParticleDescriptionQuad;
class ParticleEmitterDescription;
class ParticleQuad;
class Shader;
class StaticShader;
class Camera;
class Object;

class ParticleEmitter : public ParticleGenerator
{
public:
    friend struct ParticleTestAccess;

    // ParticleEmitter::LocalShaderPrimitive (RTTI vtable, 0x38 bytes; a MemoryBlockManager pool in the original) is the drawable of one emitter.
    //   +4 const ParticleEmitter &   +8 DynamicVertexBuffer (position | color0 | one 2d texture set, 0x20 bytes)   +0x28 camera   +0x2c object
    //   +0x30 const Shader *   +0x34 float depth squared sort key
    //   pool creation, pool new / placement new / delete.  The pool is the shared MemoryBlockManager
    //   "ParticleEmitter::LocalShaderPrimitive memoryBlockManager"; its element size is the original 0x38 or sizeof here, whichever is larger.
    //   getVertexBufferFormat (0x1109) constructor deleting destructor / destructor alter (slot 2)
    //   prepareToView getPosition_w getDepthSquaredSortKey getVertexBufferSortKey
    //   prepareToDraw (= the emitter's draw, which fills the vertex buffer)
    //   draw (no culling, drawTriangleList, then counter clockwise culling again)
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static void install();     // creates the pool; ParticleEmitter::install calls it
        static void remove();      // "ParticleEmitter::LocalShaderPrimitive::remove"
        static void *operator new(size_t byteCount);
        static void *operator new(size_t byteCount, void *where);
        static void operator delete(void *block);
        static void operator delete(void *block, void *where);
        static VertexBufferFormat getVertexBufferFormat();
        explicit LocalShaderPrimitive(const ParticleEmitter &owner);
        virtual ~LocalShaderPrimitive();

        // ShaderPrimitive overrides by slot: 2 alter, 3 prepareToView, 4 getPosition_w, 5 getDepthSquaredSortKey
        // 6 getVertexBufferSortKey, 7 prepareToDraw, 8 draw
        virtual float alter(float elapsed);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        const DynamicVertexBuffer &getVertexBuffer() const { return m_vertexBuffer; }
        const Shader *getShader() const { return m_shader; }

        const ParticleEmitter       &m_particleEmitter;          // +4
        mutable DynamicVertexBuffer  m_vertexBuffer;             // +8
        const Camera                *m_camera;                   // +0x28
        const Object                *m_object;                   // +0x2c
        const Shader                *m_shader;                   // +0x30
        float                        m_depthSquaredSortKey;      // +0x34

    private:
        LocalShaderPrimitive() = delete;
        LocalShaderPrimitive(const LocalShaderPrimitive &) = delete;
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &) = delete;
    };

    // SetupClientGame::install stores three debug text callbacks in
    // a0 / a4.  Nothing in the image reads them (their readers, the debug drawing, have no caller).
    static void setDebugTextHook0(const void *hook);
    static void setDebugTextHook1(const void *hook);
    static void setDebugTextHook2(const void *hook);
    static const void *getDebugTextHook(int index);                // test access to the three slots
    static void install();
    static void remove();
    static int getGlobalCount();                                   // a reconstruction counter (no counterpart in the original)
    static void *operator new(size_t byteCount);
    static void *operator new(size_t byteCount, void *where);
    static void operator delete(void *block);
    static void operator delete(void *block, void *where);

    ParticleEmitter(const ParticleEmitterDescription &description, const ParticleEffectAppearance *effect);
    virtual ~ParticleEmitter();                                                                               // slot 0

    // the ParticleGenerator virtuals, in slot order 1 .. 9
    virtual void addToCameraScene(const Camera *viewer, const Object *viewObject) const;
    virtual void alter(float elapsed);
    virtual void restart();
    virtual bool isDeletable() const;
    virtual void setOwner(Object *newOwner);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual int getParticleCount() const;
    virtual const BoxExtent &getExtent() const;

    bool hasAliveParticles() const;
    int getParticleCountIncludingAttachments() const;
    const Particle &getParticle(int index) const;
    int getCurrentLoopCount() const;

    // ---- reconstruction support: emitter state that the original exposes only through its members (tests, the renderer) ----
    float getLifeTime() const { return m_lifeTime; }
    float getAge() const { return m_age; }
    float getTimeElapsed() const { return m_timeElapsed; }
    float getStartDelay() const { return m_startDelay; }
    int   getLoopCount() const { return m_loopCount; }
    bool isEnabledState() const { return m_enabled; }
    float getLodPercent() const { return m_lodPercent; }
    float getNewParticles() const { return m_newParticles; }
    const Vector &getAverageParticlePosition() const { return m_averageParticlePosition; }
    const Vector &getAverageParticleVelocity() const { return m_averageParticleVelocity; }
    const Transform &getPreviousTransform_o2w() const { return m_previousTransform_o2w; }
    MemoryBlockManagedObject *getObject() const { return m_object.getPointer(); }
    const LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }
    float getParticleForwardVelocityMaintained() const { return m_particleForwardVelocityMaintained; }
    float getParticleUpVelocityMaintained() const { return m_particleUpVelocityMaintained; }
    const SoundId &getSoundId() const { return m_soundId; }
    int   getParticleAttachmentCount() const { return m_particleAttachments ? static_cast<int>(m_particleAttachments->size()) : 0; }

    // the quad geometry that the vertex fill uses; `up` and `side` are outputs
    void calculateRenderOrientationVectors(const ParticleDescriptionQuad *quadDescription, ParticleQuad &quad, Vector &up, Vector &side,
                                           const Transform &viewTransform) const;
    // computes the camera Z distance of every particle, then the order the vertex fill uses (farthest first)
    void sortParticles() const;

private:
    using Particles = std::vector<Particle *>;
    using ParticleAttachments = std::vector<Watcher<ParticleAttachment> >;

    ParticleEmitter(const ParticleEmitter &) = delete;
    ParticleEmitter &operator=(const ParticleEmitter &) = delete;

    // life of the particles: removeAllParticles, removeAllAttachments, loop, draw, drawParticlesQuad
    void removeAllParticles();
    void removeAllAttachments();
    void loop();
    void draw() const;
    void drawParticlesQuad(const ParticleDescriptionQuad *quadDescription) const;
    float getAgePercent() const;
    void initializeSingleParticle(Particle &particle);
    void createSingleParticle(float deltaTime);
    void createSingleParticleMesh(const ParticleDescriptionMesh *meshDescription, float deltaTime);
    void createSingleParticleQuad(const ParticleDescriptionQuad *quadDescription, float deltaTime);
    void updateExistingParticles(float deltaTime);
    void updateSingleParticle(Particle *particle, float deltaTime);
    void removeOldParticles();
    void removeOldAttachments();
    void createNewParticles(float deltaTime);
    void frameFirst();
    void frameLast();
    void calculateLod();
    bool isInfiniteLooping() const;
    void createParticleAttachment(Particle &particle, const std::string &attachmentPath, float deltaTime);

    // data members in object order; the offsets are in the layout table at the top
    const ParticleEmitterDescription *const m_particleEmitterDescription;   // +0x3c
    Particles                        *m_particles;                         // +0x40
    ParticleAttachments              *m_particleAttachments;               // +0x44
    float                             m_lifeTime, m_age, m_timeElapsed;    // +0x48, +0x4c, +0x50
    bool                              m_enabled, m_frameFirst, m_frameLast;   // +0x54, +0x55, +0x56
    float                             m_newParticles;                      // +0x58
    LocalShaderPrimitive             *m_localShaderPrimitive;              // +0x5c
    Watcher<MemoryBlockManagedObject> m_object;                            // +0x60
    Transform                         m_previousTransform_o2w;             // +0x68
    float                             m_startDelay;                        // +0x98
    int                               m_loopCount, m_currentLoop;          // +0x9c, +0xa0
    SoundId                           m_soundId;                           // +0xa4

    // the iterators over the sixteen curves of the description (+0x2b0 .. +0x328, eight bytes each)
    WaveFormControlPointIter m_iterEmitterTranslationX, m_iterEmitterTranslationY, m_iterEmitterTranslationZ;
    WaveFormControlPointIter m_iterEmitterRotationX, m_iterEmitterRotationY, m_iterEmitterRotationZ;
    WaveFormControlPointIter m_iterEmitterDistance, m_iterEmitterShapeSize, m_iterEmitterSpread;
    WaveFormControlPointIter m_iterParticleGenerationRate, m_iterParticleEmitSpeed, m_iterParticleInheritVelocityPercent;
    WaveFormControlPointIter m_iterParticleClusterCount, m_iterParticleClusterRadius, m_iterParticleLifeTime, m_iterParticleWeight;

    float                             m_particleForwardVelocityMaintained, m_particleUpVelocityMaintained;   // +0x330, +0x334
    float                             m_lodPercent, m_accumulatedDistance;                                   // +0x338, +0x33c
    mutable Vector                    m_currentCameraPosition_w;           // +0x340
    Vector                            m_averageParticlePosition;           // +0x34c
    Vector                            m_averageParticleVelocity;           // +0x358
};

#endif
