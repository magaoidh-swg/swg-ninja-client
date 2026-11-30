// SkeletalAppearanceTemplate.h -- the ".sat" appearance template: the mesh generator (.mgn / .lmg) names, the skeleton templates (.skt / .slod) with their attachment
// transforms, the .skt -> .lat animation table mapping, the optional LOD distance table and the render hints.
//
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCETEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "CrcStrings.h"

#include <map>
#include <string>
#include <vector>

class AnimationEnvironment;
class AnimationStatePath;
class Appearance;
class Iff;
class IffWriter;
class LodDistanceTable;
class LogicalAnimationTableTemplate;
class MeshGeneratorTemplate;
class SkeletalAppearance2;
class Skeleton;
class SkeletonTemplate;
class TransformAnimationController;
class TransformAnimationResolver;
class TransformNameMap;

class SkeletalAppearanceTemplate : public AppearanceTemplate
{
public:
    struct SkeletonTemplateInfo
    {
        SkeletonTemplateInfo(const char *skeletonTemplateName, const char *attachmentTransformName);
        CrcLowerString m_skeletonTemplateName;      // +0
        CrcLowerString m_attachmentTransformName;   // +0x10
    };
    typedef std::vector<Skeleton *> SkeletonVector;

    static void install();                                                       // ExitChain "SkeletalAppearanceTemplate", binding 'SMAT'
    static void remove();
    static bool isInstalled();
    // diagnostics: bytes / children left unread by the loaders (the original skips them silently; three shipped files carry such garbage)
    static int getIgnoredTrailingByteCount();
    static int getIgnoredChildCount();
    static AppearanceTemplate *load(const char *name, Iff *iff);

    SkeletalAppearanceTemplate();
    SkeletalAppearanceTemplate(const char *name, Iff &iff);
    virtual ~SkeletalAppearanceTemplate();

    // engine run-time interface
    int  getMeshGeneratorCount() const;
    const CrcLowerString &getMeshGeneratorName(int index) const;
    int  getSkeletonTemplateCount() const;
    const SkeletonTemplateInfo &getSkeletonTemplateInfo(int index) const;
    const CrcLowerString &getSkeletonTemplateName(const SkeletonTemplateInfo &info) const { return info.m_skeletonTemplateName; }
    bool skeletonTemplateHasAttachmentTransform(const SkeletonTemplateInfo &info) const;
    const CrcLowerString &getSkeletonTemplateAttachmentTransformName(const SkeletonTemplateInfo &info) const { return info.m_attachmentTransformName; }
    const CrcLowerString &getAnimationStateGraphTemplateName() const;

    int  getRootSkeletonTemplateDetailCount() const;                             // inlined by its callers (fetch root, getDetailCount, release)
    void createSkeletonLods(SkeletonVector &skeletons, TransformAnimationResolver &animationResolver) const;
    const CrcLowerString &lookupLatForSkeleton(CrcString const &skeletonPathName) const;
    const LodDistanceTable *getLodDistanceTable() const { return m_lodDistanceTable; }   // inline
    bool shouldCreateAnimationController() const { return m_createAnimationController; }
    TransformAnimationController *createAnimationController(CrcString const &skeletonTemplateName, const TransformNameMap *layoutTransformNameMap,
                                                            AnimationEnvironment &animationEnvironment, Appearance *ownerAppearance, int channel,
                                                            AnimationStatePath const &initialPath) const;

    virtual Appearance *createAppearance() const;
    virtual void preloadAssets() const;
    virtual void preloadAssetsLight() const;
    virtual void garbageCollect() const;

    bool hasAsgController() const;                                               // inline (state graph name non-empty)
    bool hasAshController() const;                                               // inline
    bool mustUseSoftSkinning() const { return m_mustUseSoftSkinning; }
    bool getAlwaysPlayActionGeneratorAnimations() const { return m_alwaysPlayActionGeneratorAnimations; }
    bool hasMissingAssetsFlag() const { return m_missingAssets; }                // +0x5c

    // tools construction interface
    int  addMeshGenerator(const char *meshGeneratorName);
    void removeMeshGenerator(int index);
    int  addSkeletonTemplate(const char *skeletonTemplateName, const char *attachmentTransformName);
    void removeSkeletonTemplate(int index);
    void setCreateAnimationController(bool createController) { m_createAnimationController = createController; }
    void setSktToLatMapping(const CrcLowerString &sktReferenceName, const CrcLowerString &latReferenceName);
    void setAnimationStateGraphTemplateName(const CrcLowerString &pathName);
    void write(IffWriter &iff) const;

    // test access
    size_t getPreloadedMeshGeneratorCount() const { return m_meshGenerators.size(); }
    size_t getPreloadedSkeletonTemplateCount() const { return m_skeletonTemplates.size(); }
    size_t getPreloadedLatCount() const { return m_latVector.size(); }
    size_t getSktToLatMappingCount() const { return m_sktToLatMap ? m_sktToLatMap->size() : 0; }
    // the (skeleton, lat) pairs in map order
    std::vector<std::pair<std::string, std::string> > getSktToLatMappings() const;

private:
    typedef std::map<PersistentCrcString, CrcLowerString> NameMap;

    SkeletalAppearanceTemplate(const SkeletalAppearanceTemplate &);
    SkeletalAppearanceTemplate &operator=(const SkeletalAppearanceTemplate &);

    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void write_0002(IffWriter &iff) const;
    void write_0003(IffWriter &iff) const;
    bool hasMissingAssets() const;

    std::vector<CrcLowerString>        *m_meshGeneratorNames;                    // +0x20
    std::vector<SkeletonTemplateInfo>  *m_skeletonTemplateInfo;                  // +0x24
    bool                                m_createAnimationController;             // +0x28
    CrcLowerString                     *m_animationStateGraphTemplateName;       // +0x2c
    NameMap                            *m_sktToLatMap;                           // +0x30
    LodDistanceTable                   *m_lodDistanceTable;                      // +0x34
    mutable std::vector<const MeshGeneratorTemplate *>          m_meshGenerators;     // +0x38
    mutable std::vector<const SkeletonTemplate *>               m_skeletonTemplates;  // +0x44
    mutable std::vector<const LogicalAnimationTableTemplate *>  m_latVector;          // +0x50
    bool                                m_missingAssets;                         // +0x5c
    bool                                m_mustUseSoftSkinning;                   // +0x5d
    bool                                m_alwaysPlayActionGeneratorAnimations;   // +0x5e
};

#endif
