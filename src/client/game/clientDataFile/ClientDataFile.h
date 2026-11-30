// ClientDataFile.h -- the client side data of a shared object template (.cdf, FORM CLDF / 0000): child objects, lights, glows, damage levels, on/off
// objects, flags, banners, baked wearables, vehicle thrusters, event -> effect bindings, ambient sounds, customization overrides ...
//
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILE_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILE_H

#include "ClientDataFileParts.h"
#include "CrcStrings.h"
#include "Plane.h"
#include "Property.h"
#include "SharedObjectTemplateClientData.h"
#include "Vector.h"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Appearance;
class AppearanceTemplate;
class ClientEffectTemplate;
class ClientWeaponObjectTemplate;
class HardpointObject;
class Iff;
class Light;
class Object;
class ObjectTemplate;
class SharedObjectTemplate;
class SkeletalAppearanceTemplate;
class SoundTemplate;
class Transform;

class ClientDataFile : public SharedObjectTemplateClientData
{
    // shorthands for the asset pointers the blocks keep once they are preloaded
    using AppearanceRef = AppearanceTemplate const *;
    using SoundRef = SoundTemplate const *;
    using EffectRef = ClientEffectTemplate const *;

public:
    // ======== the blocks of a client data file (nested classes of ClientDataFile in the binary) ========

    // TransformChildObject: 0x8c bytes, read from CHLD / CHL2 / WING
    struct TransformChildObject
    {
        TransformChildObject();
        ~TransformChildObject();

        bool m_useHardpoint;                                                  // +0x00
        Vector m_position, m_orientation;                                     // +0x04, +0x10 (radians)
        std::string m_hardpointName, m_objectTemplateName, m_appearanceTemplateName;   // +0x1c, +0x28, +0x34
        Vector m_rotationsPerSecond, m_seesawsPerSecond;                      // +0x40, +0x4c
        float m_seesawMagnitude;                                              // +0x58 (radians)
        Vector m_springOffset;                                                // +0x5c
        float m_springsPerSecond, m_rotation, m_rotationTime;                 // +0x68, +0x6c (radians, WING), +0x70
        std::string m_soundTemplateName;                                      // +0x74
        AppearanceRef m_appearanceTemplate;                                   // +0x80
        ObjectTemplate const *m_objectTemplate;                               // +0x84
        SoundRef m_soundTemplate;                                             // +0x88
    };

    // HardpointChildObject: 0x1c bytes, HOBJ (load)
    struct HardpointChildObject
    {
        HardpointChildObject();
        ~HardpointChildObject();
        void load(Iff &source);

        std::string m_appearanceTemplateName, m_hardpointName;   // +0x00, +0x0c
        AppearanceRef m_appearanceTemplate;                      // +0x18
    };

    // InitialHardpointChildObject: 0x28 bytes, IHOB (load)
    struct InitialHardpointChildObject
    {
        InitialHardpointChildObject();
        ~InitialHardpointChildObject();
        void load(Iff &source);

        std::string m_appearanceTemplateName, m_hardpointName;        // +0x00, +0x0c
        float m_recoilDistance, m_recoilRate, m_recoilReturnRate;     // +0x18, +0x1c, +0x20
        AppearanceRef m_appearanceTemplate;                           // +0x24
    };

    // LightObject (ClientDataFileNamespace in the binary): 0x58 bytes, vtable, read from LOBJ / HLOB.
    // Constructor, destructor, read (readLightObject).
    struct LightObject
    {
        LightObject();
        virtual ~LightObject();
        void read(Iff &source);

        int m_type;                                       // +0x04: 1 constant, 2 flicker, otherwise no light
        std::string m_appearanceTemplateName;             // +0x08
        VectorArgb m_color1, m_color2;                    // +0x14, +0x24 (alpha 1)
        float m_range1, m_range2, m_time1, m_time2;       // +0x34 .. +0x40
        float m_constantAttenuation, m_linearAttenuation, m_quadraticAttenuation;   // +0x44, +0x48, +0x4c
        bool m_dayNightAware;                             // +0x50: the file value != 0
        AppearanceRef m_appearanceTemplate;               // +0x54
    };

    // HardpointLightObject: 0x64 bytes, vtable; constructor, destructor
    struct HardpointLightObject : LightObject
    {
        HardpointLightObject();
        std::string m_hardpointName;             // +0x58
    };

    // TransformLightObject: 0x70 bytes, vtable; constructor, destructor
    struct TransformLightObject : LightObject
    {
        TransformLightObject();
        Vector m_position;                       // +0x58
        Vector m_orientation;                    // +0x64: never read from the file, so always 0 in this build
    };

    // SunTrackingObjectData: 0x54 bytes, SUNT
    struct SunTrackingObjectData
    {
        SunTrackingObjectData();
        ~SunTrackingObjectData();

        // the yawing base
        std::string m_sunTrackingAppearanceTemplateName;                                           // +0x00
        CrcLowerString m_sunTrackingHardpointName;                                                 // +0x0c
        float m_sunTrackingYawMaximumRadiansPerSecond;                                             // +0x1c
        // the pitching barrel
        std::string m_barrelAppearanceTemplateName;                                                // +0x20
        CrcLowerString m_barrelHardpointName;                                                      // +0x2c
        float m_barrelPitchMinimumRadians, m_barrelPitchMaximumRadians, m_barrelPitchMaximumRadiansPerSecond;   // +0x3c, +0x40, +0x44
        bool m_valid;                                                                              // +0x48
        AppearanceRef m_sunTrackingAppearanceTemplate, m_barrelAppearanceTemplate;                 // +0x4c, +0x50
    };

    // TurretObjectData: 0x7c bytes, TURR
    struct TurretObjectData
    {
        TurretObjectData();
        ~TurretObjectData();

        // the yawing turret
        std::string m_turretAppearanceTemplateName;                                                // +0x00
        CrcLowerString m_turretHardpointName;                                                      // +0x0c
        float m_turretYawMaximumRadiansPerSecond;                                                  // +0x1c
        // the pitching barrel
        std::string m_barrelAppearanceTemplateName;                                                // +0x20
        CrcLowerString m_barrelHardpointName;                                                      // +0x2c
        float m_barrelPitchMinimumRadians, m_barrelPitchMaximumRadians, m_barrelPitchMaximumRadiansPerSecond;   // +0x3c, +0x40, +0x44
        // the weapon it fires
        std::string m_weaponObjectTemplateName;                                                    // +0x48
        CrcLowerString m_muzzleHardpointName;                                                      // +0x54
        float m_speed, m_expirationTime;                                                           // +0x64, +0x68
        bool m_valid;                                                                              // +0x6c
        AppearanceRef m_turretAppearanceTemplate, m_barrelAppearanceTemplate;                      // +0x70, +0x74
        ClientWeaponObjectTemplate const *m_weaponObjectTemplate;                                  // +0x78
    };

    // DamageProperty: 0x10 bytes, vtable, property id 0xa0bd02c5.  Constructor: Property and index 0; destructor
    class DamageProperty : public Property
    {
    public:
        static PropertyId getClassPropertyId() { return 0xa0bd02c5u; }

        explicit DamageProperty(Object &owner);
        ~DamageProperty() override;

        int getCurrentDamageLevelIndex() const { return m_currentDamageLevelIndex; }
        void setCurrentDamageLevelIndex(int level) { m_currentDamageLevelIndex = level; }

    private:
        DamageProperty() = delete;
        DamageProperty(DamageProperty const &) = delete;
        DamageProperty &operator=(DamageProperty const &) = delete;

        int m_currentDamageLevelIndex;           // +0x0c
    };

    // DamageLevel: 0x5c bytes, DAMA
    struct DamageLevel
    {
        DamageLevel();
        ~DamageLevel();

        float m_minimumDamageLevel, m_maximumDamageLevel;                     // +0x00, +0x04
        std::string m_clientEffectTemplateName, m_appearanceTemplateName;     // +0x08, +0x14
        bool m_useHardpoint;                                                  // +0x20
        Vector m_position, m_orientation;                                     // +0x24, +0x30 (radians)
        std::string m_hardpointName, m_ambientSoundTemplateName;              // +0x3c, +0x48
        AppearanceRef m_appearanceTemplate;                                   // +0x54
        EffectRef m_clientEffectTemplate;                                     // +0x58
    };

    // OnOffObject: 0x48 bytes, ONOF
    struct OnOffObject
    {
        OnOffObject();
        ~OnOffObject();

        bool m_on;                                                            // +0x00
        std::string m_appearanceTemplateName;                                 // +0x04
        bool m_useHardpoint;                                                  // +0x10
        Vector m_position, m_orientation;                                     // +0x14, +0x20 (radians)
        std::string m_hardpointName, m_ambientSoundTemplateName;              // +0x2c, +0x38
        AppearanceRef m_appearanceTemplate;                                   // +0x44
    };

    // CustomizationInt: 0x10 bytes, CSSI
    struct CustomizationInt
    {
        CustomizationInt(char const *name, int initial)
            : m_variableName(name), m_value(initial)
        {
        }
        std::string m_variableName;              // +0x00
        int         m_value;                     // +0x0c
    };

    // Wearable: 0x10 bytes, WEAR -- the baked wearables of a skeletal object.
    // load_0000, concludeApply, apply, preloadAssets (appearance template slot 3).
    class Wearable
    {
    public:
        struct VariableSetting
        {
            VariableSetting(char const *name, int initial)
                : m_variableName(name), m_value(initial)
            {
            }
            std::string m_variableName;          // +0x00
            int         m_value;                 // +0x0c
        };
        using VariableSettings = std::vector<VariableSetting *>;

        static Wearable *load_0000(Iff &source);
        static void concludeApply(Object *wearer);
        ~Wearable();

        void apply(Object *wearer) const;
        void preloadAssets() const;
        SkeletalAppearanceTemplate const *getAppearanceTemplate() const { return m_appearanceTemplate; }
        VariableSettings const &getVariableSettings() const { return m_variableSettings; }

    private:
        explicit Wearable(Iff &source);
        Wearable(Wearable const &) = delete;
        Wearable &operator=(Wearable const &) = delete;

        SkeletalAppearanceTemplate *m_appearanceTemplate;   // +0x00
        VariableSettings m_variableSettings;                // +0x04
    };

    // Flag: 0x2c bytes, FLAG.  load_0000, apply, preloadAssets.
    class Flag
    {
    public:
        static Flag *load_0000(Iff &source);
        ~Flag();

        void apply(Object *parent) const;
        void preloadAssets() const;
        CrcString const &getAppearanceTemplateName() const { return m_appearanceTemplateName; }
        CrcString const &getHardpointName() const { return m_hardpointName; }
        float getWindSpeedScale() const { return m_windSpeedScale; }
        float getMaxAnimationSpeed() const { return m_maxAnimationSpeed; }

    private:
        explicit Flag(Iff &source);
        Flag(Flag const &) = delete;
        Flag &operator=(Flag const &) = delete;

        PersistentCrcString m_appearanceTemplateName;          // +0x00
        mutable AppearanceRef m_appearanceTemplate;            // +0x10
        PersistentCrcString m_hardpointName;                   // +0x14, default "flag"
        float m_windSpeedScale, m_maxAnimationSpeed;           // +0x24, +0x28: defaults 1 and 10
    };

    // Banner: 0x30 bytes, BANR.  load_0000, destructor, apply, preloadAssets.
    class Banner
    {
    public:
        static Banner *load_0000(Iff &source);
        ~Banner();

        void apply(Object *parent) const;
        void preloadAssets() const;
        CrcString const &getAppearanceTemplateName() const { return m_appearanceTemplateName; }
        CrcString const &getHardpointName() const { return m_hardpointName; }
        float getWindSpeedScale() const { return m_windSpeedScale; }
        float getLiftRadiansPerUnitSpeed() const { return m_liftRadiansPerUnitSpeed; }
        float getMaxAnimationSpeed() const { return m_maxAnimationSpeed; }

    private:
        explicit Banner(Iff &source);
        Banner(Banner const &) = delete;
        Banner &operator=(Banner const &) = delete;

        PersistentCrcString m_appearanceTemplateName;          // +0x00
        mutable AppearanceRef m_appearanceTemplate;            // +0x10
        PersistentCrcString m_hardpointName;                   // +0x14, default "banner"
        // +0x24, +0x28, +0x2c: defaults 1, 90 degrees / 10 (in radians) and 10
        float m_windSpeedScale, m_liftRadiansPerUnitSpeed, m_maxAnimationSpeed;
    };

    // VehicleThrusterData: 0x74 bytes, VTHR.  Constructor, destructor, load.
    struct VehicleThrusterData
    {
        VehicleThrusterData();
        ~VehicleThrusterData();
        void load(Iff &source);

        std::vector<HardpointChildObject *> m_hardpointEffects;   // +0x00 (the binary points at a heap vector)
        float m_damageLevelMin;                                  // +0x04, default 1
        VehicleThrusterSoundData m_soundData;                    // +0x08
    };

    using ClearFloraEntryList = std::vector<std::pair<Vector, float> >;
    using StringVector = std::vector<std::string>;
    using BreakpointVector = std::vector<Breakpoint>;
    using InterpolatedSoundVector = std::vector<InterpolatedSound>;
    using ObjectVector = std::vector<Object *>;
    using PlaneVector = std::vector<Plane>;

    // ======== class services ========

    // the MemoryBlockManager of 0x84 byte elements
    static void *operator new(size_t bytes);
    static void operator delete(void *memory);

    static void install();
    static void remove();
    static ClientDataFile *create(std::string const &path);  // bound to the tag CLDF

    // ClientDataFileNamespace helpers (public: the tests and the vehicle thruster code of other packages call them):
    // findHardpointParent, addHardpointObjectToFirstAppropriateParent, removeChildObjects, createLight
    static Object *findHardpointParent(Object &start, CrcString const &hardpoint, Transform &hardpointToParent);
    static bool addHardpointObjectToFirstAppropriateParent(HardpointObject &child, Object &candidateParent);
    static void removeChildObjects(Object *owner, char const *label);
    static Light *createLight(LightObject const &description);

    // ======== one data file ========

    explicit ClientDataFile(char const *path);
    virtual ~ClientDataFile();

    virtual void preloadAssets() const;
    void loadFromIff(Iff &source);                           // load

    // applying the data to an object: everything, the glows (skipSelfGlows is its char parameter), a damage change,
    // an on / off switch, the destruction effect
    void apply(Object *target) const;
    void applyGlows(Object &target, bool skipSelfGlows) const;
    void applyDamage(Object *target, bool on, float currentDamageLevel, float desiredDamageLevel) const;
    void applyOnOff(Object *target, bool on) const;
    void playDestructionEffect(Object const &target) const;

    CrcLowerString const &getEffectForEvent(CrcLowerString const &eventName) const;
    bool hasWearables() const;

    ClearFloraEntryList const *getClearFloraEntryList() const
    {
        if (m_clearFloraEntryList.empty())
            return nullptr;
        return &m_clearFloraEntryList;
    }

    // the vehicle thrusters: by damage change, by index, first set up
    bool updateVehicleThrusters(Object &vehicle, float oldDamageLevel, float newDamageLevel, ObjectVector &thrusterObjects, VehicleThrusterSoundData &soundOut) const;
    bool updateVehicleThrusters(Object &vehicle, int thrusterIndex, ObjectVector &thrusterObjects, VehicleThrusterSoundData &soundOut) const;
    bool initVehicleThrusters(Object &vehicle, ObjectVector &thrusterObjects, VehicleThrusterSoundData &soundOut) const;

    std::vector<VehicleGroundEffectData *> const *getVehicleGroundEffectsData() const
    {
        if (m_vehicleGroundEffectDataList.empty())
            return nullptr;
        return &m_vehicleGroundEffectDataList;
    }
    // the +0x68 neighbour
    std::vector<ContrailData *> const *getContrailDataVector() const
    {
        if (m_contrailDataVector.empty())
            return nullptr;
        return &m_contrailDataVector;
    }
    InterpolatedSound const *getInterpolatedSound() const { return m_interpolatedSound.get(); }

    // with explicit breakpoints, and with the file's own
    bool processBreakpoints(Object const &target, BreakpointVector const &candidates, float probabilityDelta, PlaneVector &planesOut) const;
    bool processBreakpoints(Object const &target, float probabilityDelta, PlaneVector &planesOut) const;

    void getAllChildObjects(StringVector &namesOut) const;
    void getAllChildAppearances(StringVector &namesOut) const;
    DestructionSequence const *getDestructionSequence() const { return m_destructionSequence.get(); }

    InterpolatedSoundVector const *getInterpolatedSoundVector() const
    {
        if (!m_hasInterpolatedSoundVector)
            return nullptr;
        return &m_interpolatedSoundVector;
    }

    // ---- read access to the loaded blocks (tests, tools) ----
    std::vector<TransformChildObject *> const &getTransformChildObjects() const { return m_transformChildObjectList; }
    std::vector<HardpointChildObject *> const &getHardpointChildObjects() const { return m_hardpointChildObjectList; }
    std::vector<InitialHardpointChildObject *> const &getInitialHardpointChildObjects() const { return m_initialHardpointChildObjectList; }
    std::vector<TransformLightObject *> const &getTransformLightObjects() const { return m_transformLightObjectList; }
    std::vector<HardpointLightObject *> const &getHardpointLightObjects() const { return m_hardpointLightObjectList; }
    std::map<CrcLowerString, CrcLowerString> const &getEventToEffectMap() const { return m_eventToEffectMap; }
    std::string const *getAmbientSoundFileName() const { return m_hasAmbientSoundFileName ? &m_ambientSoundFileName : nullptr; }
    SunTrackingObjectData const *getSunTrackingObjectData() const { return m_sunTrackingObjectData.get(); }
    TurretObjectData const *getTurretObjectData() const { return m_turretObjectData.get(); }
    std::vector<DamageLevel *> const &getDamageLevels() const { return m_damageLevelList; }
    std::vector<OnOffObject *> const &getOnOffObjects() const { return m_onOffObjectList; }
    std::vector<Wearable *> const &getWearables() const { return m_wearableList; }
    std::vector<Flag *> const &getFlags() const { return m_flagList; }
    std::vector<Banner *> const &getBanners() const { return m_bannerList; }
    std::vector<CustomizationInt *> const &getCustomizationInts() const { return m_customizationIntList; }
    std::vector<VehicleThrusterData *> const &getVehicleThrusterDataList() const { return m_vehicleThrusterDataList; }
    std::vector<GlowData *> const &getGlowDataVector() const { return m_glowDataVector; }
    BreakpointVector const &getBreakpointVector() const { return m_breakpointVector; }
    ClientEffectTemplate const *getDestructionEffect() const { return m_destructionEffect; }
    // sizes of the template caches getEffectForEvent / cacheClientEffectTemplate / cacheSoundTemplate fill (keyed by the normalised name)
    int getCachedClientEffectTemplateCount() const { return static_cast<int>(m_cachedClientEffectTemplateMap.size()); }
    int getCachedSoundTemplateCount() const { return static_cast<int>(m_cachedSoundTemplateMap.size()); }

private:
    ClientDataFile() = delete;
    ClientDataFile(ClientDataFile const &) = delete;
    ClientDataFile &operator=(ClientDataFile const &) = delete;

    // DataResource slot 5 (ClientDataTemplateList::release): not reconstructed, there is nothing to release
    virtual void release() const;

    void load(Iff &source);
    void load_0000(Iff &source);
    void applyAmbientSounds(Object *target, bool on) const;
    void applyDamage(Object *target, int levelIndex) const;
    void attachSound(Object const *target, std::string const &soundName) const;
    void applyCustomizationVariableOverrides(Object &target) const;
    int findVehicleThrusterIndex(float damageLevel) const;
    void cacheClientEffectTemplate(char const *path) const;
    void cacheSoundTemplate(char const *path) const;

    // The template caches.  The binary keys a std::map by a CrcString * (the template's own name, or a new PersistentCrcString when the template does
    // not exist); here the key is the normalised name and the value the fetched template or NULL.
    using EffectCache = std::map<CrcLowerString, EffectRef>;
    using SoundCache = std::map<CrcLowerString, SoundRef>;

    // the blocks, in the binary's member order; each list owns its elements
    template <typename T> using Owned = std::vector<T *>;
    template <typename T> using Single = std::unique_ptr<T>;

    mutable EffectCache m_cachedClientEffectTemplateMap;                        // +0x18
    mutable SoundCache m_cachedSoundTemplateMap;                                // +0x1c
    Owned<TransformChildObject> m_transformChildObjectList;                     // +0x20
    Owned<HardpointChildObject> m_hardpointChildObjectList;                     // +0x24
    Owned<InitialHardpointChildObject> m_initialHardpointChildObjectList;       // +0x28
    Owned<TransformLightObject> m_transformLightObjectList;                     // +0x2c
    Owned<HardpointLightObject> m_hardpointLightObjectList;                     // +0x30
    std::map<CrcLowerString, CrcLowerString> m_eventToEffectMap;                // +0x34
    std::string m_ambientSoundFileName;                                         // +0x38 (present when the flag is set)
    bool m_hasAmbientSoundFileName;
    Single<SunTrackingObjectData> m_sunTrackingObjectData;                      // +0x3c
    Single<TurretObjectData> m_turretObjectData;                                // +0x40
    ClearFloraEntryList m_clearFloraEntryList;                                  // +0x44
    Owned<DamageLevel> m_damageLevelList;                                       // +0x48
    Owned<OnOffObject> m_onOffObjectList;                                       // +0x4c
    Owned<Wearable> m_wearableList;                                             // +0x50
    Owned<Flag> m_flagList;                                                     // +0x54
    Owned<Banner> m_bannerList;                                                 // +0x58
    Owned<CustomizationInt> m_customizationIntList;                             // +0x5c
    Owned<VehicleThrusterData> m_vehicleThrusterDataList;                       // +0x60
    Owned<VehicleGroundEffectData> m_vehicleGroundEffectDataList;               // +0x64
    Owned<ContrailData> m_contrailDataVector;                                   // +0x68
    Owned<GlowData> m_glowDataVector;                                           // +0x6c
    Single<InterpolatedSound> m_interpolatedSound;                              // +0x70
    BreakpointVector m_breakpointVector;                                        // +0x74
    EffectRef m_destructionEffect;                                              // +0x78
    Single<DestructionSequence> m_destructionSequence;                          // +0x7c
    InterpolatedSoundVector m_interpolatedSoundVector;                          // +0x80 (present when the flag is set)
    bool m_hasInterpolatedSoundVector;
};

#endif
