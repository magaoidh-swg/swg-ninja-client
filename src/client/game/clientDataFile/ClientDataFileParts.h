// ClientDataFileParts.h -- the data blocks a client data file (.cdf, FORM CLDF 0000) is made of that are classes of their own in the binary:
// Breakpoint, ContrailData, GlowData, InterpolatedSound, DestructionSequence, VehicleGroundEffectData, VehicleThrusterSoundData.  (The blocks that the
// binary nests in ClientDataFile -- child objects, lights, damage levels, wearables, flags, banners, thrusters ... -- are declared in ClientDataFile.h.)
//
//
// The reconstruction keeps std::string / std::vector where the binary has STLport strings / vectors; the load order and the values read are identical.
// Assets (appearance templates, shader templates, client effects, sound templates) are fetched through ClientDataFileExternals::hooks().
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEPARTS_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEPARTS_H

#include "Colors.h"
#include "Vector.h"

#include <string>
#include <vector>

class Appearance;
class AppearanceTemplate;
class ClientEffectTemplate;
class Iff;
class Object;
class ObjectTemplate;
class ShaderTemplate;
class SoundTemplate;

// ======================================================================

class InterpolatedSound
{
public:
    InterpolatedSound();
    ~InterpolatedSound();
    void load(Iff &iff);                                    // INFO { hardpointName, soundTemplateName, 6 floats }

    std::string m_hardpointName;                            // +0x00
    std::string m_soundTemplateName;                        // +0x0c
    float m_volumeMin;                                      // +0x18
    float m_volumeMax;                                      // +0x1c
    float m_pitchDeltaMin;                                  // +0x20
    float m_pitchDeltaMax;                                  // +0x24
    float m_interpolationRateUp;                            // +0x28
    float m_interpolationRateDown;                          // +0x2c
};

// ======================================================================

class Breakpoint
{
public:
    Breakpoint();
    ~Breakpoint();
    void load(Iff &iff);                                    // INFO { 4 strings, 4 vectors, probability }

    std::string m_name;                                     // +0x00
    std::string m_dependency;                               // +0x0c
    std::string m_exclusion;                                // +0x18
    std::string m_hardpointName;                            // +0x24
    Vector m_point;                                         // +0x30
    Vector m_pointDelta;                                    // +0x3c  (absolute values)
    Vector m_normal;                                        // +0x48  (normalized when the hardpoint name is empty)
    Vector m_normalDelta;                                   // +0x54  (absolute values, radians)
    float m_probability;                                    // +0x60
};

// ======================================================================

class DestructionSequence
{
public:
    class DestructionChildObject
    {
    public:
        DestructionChildObject();
        void load(Iff &iff);                                // three strings (object template, appearance template, hardpoint)
        void preload();
        void unload();
        void apply(Object &parent) const;
    private:
        friend class DestructionSequence;
        std::string m_objectTemplateName;                   // +0x00
        std::string m_appearanceTemplateName;               // +0x0c
        std::string m_hardpointName;                        // +0x18
        const ObjectTemplate *m_objectTemplate;             // +0x24
        const AppearanceTemplate *m_appearanceTemplate;     // +0x28
    public:
        const std::string &getObjectTemplateName() const { return m_objectTemplateName; }
        const std::string &getAppearanceTemplateName() const { return m_appearanceTemplateName; }
        const std::string &getHardpointName() const { return m_hardpointName; }
        const ObjectTemplate *getObjectTemplate() const { return m_objectTemplate; }
        const AppearanceTemplate *getAppearanceTemplate() const { return m_appearanceTemplate; }
    };

    class ClientEffectData
    {
    public:
        ClientEffectData();
        void load(Iff &iff);                                // string, float
        void preload();
        void unload();

        std::string m_clientEffectName;                     // +0x00
        const ClientEffectTemplate *m_clientEffectTemplate; // +0x0c
        float m_nominalSize;                                // +0x10
    };

    class AmbientSoundData
    {
    public:
        AmbientSoundData();
        void load(Iff &iff);                                // string, float
        void preload();
        void unload();

        std::string m_soundTemplateName;                    // +0x00
        const SoundTemplate *m_soundTemplate;               // +0x0c
        float m_distanceFactor;                             // +0x10
    };

    DestructionSequence();
    ~DestructionSequence();
    void load(Iff &iff);
    void preload();
    void unload();
    void applyChildObjects(Object &parent) const;

    const std::vector<Breakpoint> &getBreakpoints() const { return m_breakpoints; }
    const std::vector<ClientEffectData> &getSequenceExplosions() const { return m_sequenceExplosions; }
    const std::vector<AmbientSoundData> &getAmbientSounds() const { return m_ambientSounds; }
    const std::vector<DestructionChildObject> &getDestructionChildObjects() const { return m_destructionChildObjects; }
    float getSequenceTimeLength() const { return m_sequenceTimeLength; }
    const ClientEffectData &getClientEffectDataSplit() const { return m_clientEffectSplit; }
    const ClientEffectData &getClientEffectDataFinale() const { return m_clientEffectFinale; }

private:
    DestructionSequence(const DestructionSequence &);
    DestructionSequence &operator=(const DestructionSequence &);

    float m_sequenceTimeLength;                             // +0x00
    ClientEffectData m_clientEffectSplit;                   // +0x04
    ClientEffectData m_clientEffectFinale;                  // +0x18
    std::vector<Breakpoint> m_breakpoints;                  // +0x2c (a pointer to a heap vector in the binary)
    std::vector<ClientEffectData> m_sequenceExplosions;     // +0x30
    std::vector<AmbientSoundData> m_ambientSounds;          // +0x34
    std::vector<DestructionChildObject> m_destructionChildObjects;   // +0x38
};

// ======================================================================

class GlowData
{
public:
    GlowData();
    ~GlowData();
    void load(Iff &iff);                                    // INFO { 4 strings, colour, 3 floats }, optional INF2 { position }
    Appearance *createAppearance() const;                   // new GlowAppearance (not reconstructed: ClientDataFileExternals)

    std::string m_name;                                     // +0x00
    std::string m_hardpointName;                            // +0x0c
    std::string m_shaderTemplateNameFront;                  // +0x18
    std::string m_shaderTemplateNameBack;                   // +0x24
    VectorArgb m_color;                                     // +0x30
    float m_scaleMin;                                       // +0x40
    float m_scaleMaxFront;                                  // +0x44
    float m_scaleMaxBack;                                   // +0x48
    Vector m_position;                                      // +0x4c
    const ShaderTemplate *m_shaderTemplateFront;            // +0x58
    const ShaderTemplate *m_shaderTemplateBack;             // +0x5c
private:
    GlowData(const GlowData &);
    GlowData &operator=(const GlowData &);
};

// ======================================================================

class ContrailData
{
public:
    ContrailData();
    ~ContrailData();
    void load(Iff &iff);                                    // version 0000 only, anything else is a Warning and skipped

    std::string m_name;                                     // +0x00
    std::string m_hardpointName0;                           // +0x0c
    std::string m_hardpointName1;                           // +0x18
    std::string m_swooshAppearanceName;                     // +0x24
    std::string m_overrideName;                             // +0x30
    float m_width;                                          // +0x3c
    const AppearanceTemplate *m_swooshAppearanceTemplate;   // +0x40
private:
    void load_0000(Iff &iff);
    ContrailData(const ContrailData &);
    ContrailData &operator=(const ContrailData &);
};

// ======================================================================

class VehicleGroundEffectData
{
public:
    VehicleGroundEffectData();
    ~VehicleGroundEffectData();
    void load(Iff &iff);                                    // INFO { uint8 isWaterEffect, 3 strings }

    std::string m_soundTemplateName;                        // +0x00
    bool m_isWaterEffect;                                   // +0x0c
    std::string m_hardpointName;                            // +0x10
    std::string m_appearanceTemplateName;                   // +0x1c
    const AppearanceTemplate *m_appearanceTemplate;         // +0x28
private:
    VehicleGroundEffectData(const VehicleGroundEffectData &);
    VehicleGroundEffectData &operator=(const VehicleGroundEffectData &);
};

// ======================================================================

class VehicleThrusterSoundData
{
public:
    void load(Iff &iff);                                    // nine strings

    std::string m_hardpointName;
    std::string m_idle;
    std::string m_accel;
    std::string m_decel;
    std::string m_run;
    std::string m_damageIdle;
    std::string m_damageAccel;
    std::string m_damageDecel;
    std::string m_damageRun;
};

#endif
