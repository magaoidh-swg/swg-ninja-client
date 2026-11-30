// SharedObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SHOT   operator new size 0x358
//   base class: ObjectTemplate   highest known template version: 0009
//   parameters (name : kind : original offset):
//     objectName                               StringId       +0x1c
//     detailedDescription                      StringId       +0x64
//     lookAtText                               StringId       +0xac
//     snapToTerrain                            Bool           +0xf4
//     containerType                            Integer        +0x108
//     containerVolumeLimit                     Integer        +0x120
//     tintPalette                              String         +0x138
//     slotDescriptorFilename                   String         +0x154
//     arrangementDescriptorFilename            String         +0x170
//     appearanceFilename                       String         +0x18c
//     portalLayoutFilename                     String         +0x1a8
//     clientDataFile                           String         +0x1c4
//     collisionMaterialFlags                   Integer        +0x1e0
//     collisionMaterialPassFlags               Integer        +0x1f8
//     collisionMaterialBlockFlags              Integer        +0x210
//     collisionActionFlags                     Integer        +0x228
//     collisionActionPassFlags                 Integer        +0x240
//     collisionActionBlockFlags                Integer        +0x258
//     scale                                    Float          +0x270
//     gameObjectType                           Integer        +0x288
//     sendToClient                             Bool           +0x2a0
//     scaleThresholdBeforeExtentTest           Float          +0x2b4
//     clearFloraRadius                         Float          +0x2cc
//     surfaceType                              Integer        +0x2e4
//     noBuildRadius                            Float          +0x2fc
//     onlyVisibleInTools                       Bool           +0x314
//     locationReservationRadius                Float          +0x328
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include <memory>
#include <string>
#include <vector>

class SharedObjectTemplate : public ObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SHOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x358;   // operator new size in the create function

    explicit SharedObjectTemplate(const std::string &filename);
    virtual ~SharedObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    TemplateStringId getObjectName() const;
    TemplateStringId getDetailedDescription() const;
    TemplateStringId getLookAtText() const;
    bool getSnapToTerrain() const;
    int getContainerType() const;
    int getContainerVolumeLimit() const;
    int getContainerVolumeLimitMin() const;
    int getContainerVolumeLimitMax() const;
    const std::string & getTintPalette() const;
    const std::string & getSlotDescriptorFilename() const;
    const std::string & getArrangementDescriptorFilename() const;
    const std::string & getAppearanceFilename() const;
    const std::string & getPortalLayoutFilename() const;
    const std::string & getClientDataFile() const;
    int getCollisionMaterialFlags() const;
    int getCollisionMaterialFlagsMin() const;
    int getCollisionMaterialFlagsMax() const;
    int getCollisionMaterialPassFlags() const;
    int getCollisionMaterialPassFlagsMin() const;
    int getCollisionMaterialPassFlagsMax() const;
    int getCollisionMaterialBlockFlags() const;
    int getCollisionMaterialBlockFlagsMin() const;
    int getCollisionMaterialBlockFlagsMax() const;
    int getCollisionActionFlags() const;
    int getCollisionActionFlagsMin() const;
    int getCollisionActionFlagsMax() const;
    int getCollisionActionPassFlags() const;
    int getCollisionActionPassFlagsMin() const;
    int getCollisionActionPassFlagsMax() const;
    int getCollisionActionBlockFlags() const;
    int getCollisionActionBlockFlagsMin() const;
    int getCollisionActionBlockFlagsMax() const;
    float getScale() const;
    float getScaleMin() const;
    float getScaleMax() const;
    int getGameObjectType() const;
    bool getSendToClient() const;
    float getScaleThresholdBeforeExtentTest() const;
    float getScaleThresholdBeforeExtentTestMin() const;
    float getScaleThresholdBeforeExtentTestMax() const;
    float getClearFloraRadius() const;
    float getClearFloraRadiusMin() const;
    float getClearFloraRadiusMax() const;
    int getSurfaceType() const;
    float getNoBuildRadius() const;
    float getNoBuildRadiusMin() const;
    float getNoBuildRadiusMax() const;
    bool getOnlyVisibleInTools() const;
    float getLocationReservationRadius() const;
    float getLocationReservationRadiusMin() const;
    float getLocationReservationRadiusMax() const;

    // ---- hand-written part (extra/SharedObjectTemplate.*.inc)
    virtual SharedObjectTemplate *asSharedObjectTemplate();
    virtual SharedObjectTemplate const *asSharedObjectTemplate() const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;
    bool hasPreloadedAssets() const { return (bool)m_clientAssets; }
    // the client data loader of postLoad (sets it; the client binds ClientDataTemplateList::fetch)
    typedef const class SharedObjectTemplateClientData *(*ClientDataLoader)(const char *clientDataFileName);
    static void setClientDataLoader(ClientDataLoader loader);
    static ClientDataLoader getClientDataLoader();
    const SharedObjectTemplateClientData *getClientData() const;           // +0x350 (null: no client data file, or no loader at postLoad)
    // +0x348 / +0x34c as postLoad resolved them (null: no file name, or the descriptor lists were not installed)
    const class SlotDescriptor *getSlotDescriptor() const { return static_cast<const SlotDescriptor *>(m_slotDescriptor); }
    const class ArrangementDescriptor *getArrangementDescriptor() const { return static_cast<const ArrangementDescriptor *>(m_arrangementDescriptor); }

protected:
    virtual void load(Iff &file);
    virtual void postLoad();

private:
    SharedObjectTemplate(const SharedObjectTemplate &);
    SharedObjectTemplate &operator=(const SharedObjectTemplate &);
    const SharedObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    StringIdParam m_objectName;  // orig +0x1c
    StringIdParam m_detailedDescription;  // orig +0x64
    StringIdParam m_lookAtText;  // orig +0xac
    BoolParam m_snapToTerrain;  // orig +0xf4
    IntegerParam m_containerType;  // orig +0x108
    IntegerParam m_containerVolumeLimit;  // orig +0x120
    StringParam m_tintPalette;  // orig +0x138
    StringParam m_slotDescriptorFilename;  // orig +0x154
    StringParam m_arrangementDescriptorFilename;  // orig +0x170
    StringParam m_appearanceFilename;  // orig +0x18c
    StringParam m_portalLayoutFilename;  // orig +0x1a8
    StringParam m_clientDataFile;  // orig +0x1c4
    IntegerParam m_collisionMaterialFlags;  // orig +0x1e0
    IntegerParam m_collisionMaterialPassFlags;  // orig +0x1f8
    IntegerParam m_collisionMaterialBlockFlags;  // orig +0x210
    IntegerParam m_collisionActionFlags;  // orig +0x228
    IntegerParam m_collisionActionPassFlags;  // orig +0x240
    IntegerParam m_collisionActionBlockFlags;  // orig +0x258
    FloatParam m_scale;  // orig +0x270
    IntegerParam m_gameObjectType;  // orig +0x288
    BoolParam m_sendToClient;  // orig +0x2a0
    FloatParam m_scaleThresholdBeforeExtentTest;  // orig +0x2b4
    FloatParam m_clearFloraRadius;  // orig +0x2cc
    IntegerParam m_surfaceType;  // orig +0x2e4
    FloatParam m_noBuildRadius;  // orig +0x2fc
    BoolParam m_onlyVisibleInTools;  // orig +0x314
    FloatParam m_locationReservationRadius;  // orig +0x328

    // 8-byte holder at +0x354 created by preloadAssets: { AppearanceTemplate*
    // PortalPropertyTemplate* } fetched from appearanceFilename / portalLayoutFilename.
    struct ClientAssets
    {
        explicit ClientAssets(const SharedObjectTemplate &owner);
        ~ClientAssets();
        const class AppearanceTemplate *appearanceTemplate;
        const class PortalPropertyTemplate *portalPropertyTemplate;
    };
    mutable std::unique_ptr<ClientAssets> m_clientAssets;             // +0x354
    void *m_slotDescriptor = 0;                             // +0x348 (SlotDescriptor*, resolved in postLoad)
    void *m_arrangementDescriptor = 0;                      // +0x34c (ArrangementDescriptor*, resolved in postLoad)
    void *m_clientData = 0;                                 // +0x350 (SharedObjectTemplateClientData*, set through the hook)
};

#endif
