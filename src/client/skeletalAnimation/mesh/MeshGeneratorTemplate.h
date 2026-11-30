// MeshGeneratorTemplate.h -- MeshGeneratorTemplate (shared, ref-counted mesh template), BasicMeshGeneratorTemplate, MeshGenerator (per-instance),
// MeshGeneratorTemplateList (registry / cache keyed by .mgn / .lmg path) and LodMeshGeneratorTemplate (.lmg).
//
// MeshGeneratorTemplate (vtable, sizeof 0x18): +0 vptr, +4 PersistentCrcString name, +0x14 int referenceCount.
//   ctor  dtor  release (--ref < 1 -> MeshGeneratorTemplateList::stopTracking + virtual delete, slot 5)
//   DELIBERATE DEVIATION (a fix): the reference count is shared with the asynchronous loader's worker thread, whose fetch function finds
//   the template and increments its count under the list's critical section, while the original's main thread increments (the inline fetch) and decrements
//   (release: `mov edx, [esi+0x14]; dec edx; mov [esi+0x14], edx`, then stopTracking) without it.  The original therefore has two races:
//   a lost update (the count ends one too low: a template is freed under a holder; or one too high: a leak) and
//   a resurrection (release drops the count to 0, the worker finds the template before stopTracking erases it and pins it, release deletes it under the worker's
//   reference).  tests/w22_01/w22_01_template_race_test reproduces both with the original's unlocked sequence and neither with the fix.
//   The fix: the count is atomic (fetch() stays lock free) and release takes the list's critical
//   section around the decrement and stopTracking, as the original ShaderTemplate::release / ShaderEffect::release already do with their lists' sections; the
//   template is deleted after the section is left (after stopTracking, as in the original).  The same unlocked pattern exists in Texture::release (TextureList, ".dds"), which is
//   not changed (src/client/graphics).
//   hasOnlyNonCollidableShaderTemplates (base): false.
// BasicMeshGeneratorTemplate: ctor; getDetailCount = 1; fetchBasicMeshGeneratorTemplate fetches itself.
// MeshGenerator (vtable, sizeof 0x10): +4 const MeshGeneratorTemplate*, +8 int referenceCount, +0xc vector<{handler,context}>*.
//   deleting dtor / dtor (releases the template, deletes the handler vector)  signalModified.
// MeshGeneratorTemplateList: install (ExitChain "MeshGeneratorTemplateList"), registerMeshGeneratorTemplate,
//   deregisterMeshGeneratorTemplate, fetch(Iff&), fetch(CrcString const&) (-> create=true),
//   asynchronousLoaderFetchNoCreate (-> create=false), asynchronousLoaderRelease,
//   assignAsynchronousLoaderFunctions, stopTracking, fetch(CrcString const&, bool).
// LodMeshGeneratorTemplate (vtable, sizeof 0x30): +0x18 vector<CrcLowerString*> pathNames, +0x24 vector<const BasicMeshGeneratorTemplate*> templates.
//   install(allowLod0Skipping) (memory block manager, registers MLOD with extension "lmg", ClientSkeletalAnimation/skipL0)
//   getDetailCount (= min(4, size))  fetchBasicMeshGeneratorTemplate  preloadAssets  garbageCollect
//   create  ctor (MLOD / 0000)  load_0000  dtor.
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_MESHGENERATORTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_MESHGENERATORTEMPLATE_H

#include "CrcStrings.h"
#include "Iff.h"
#include "Tag.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class ConfigFile;
class CustomizationDataAccess;
class MeshConstructionHelper;
class MeshGenerator;
class MeshGeneratorTemplate;
class BasicMeshGeneratorTemplate;
class OcclusionZoneSet;
class SkeletonHardpointSink;
class MeshShaderPrimitiveSink;
class TransformNameMap;

// ----------------------------------------------------------------------------------------------------------------------
// Hook for the original's AsynchronousLoader (sharedFile isInstalled, isEnabled, bindFetchReleaseFunctions
// add / remove).  Unbound, isEnabled() is false and every template loads synchronously (the original's behaviour with asynchronous loading
// disabled).  The client binds them to the real loader (src/shared/sharedFile/asynchronousLoader) in AsynchronousLoaderBindings::bindHooks.
struct MeshAsynchronousLoader
{
    static bool (*isInstalled)();
    static bool (*isEnabled)();
    typedef void (*Callback)(void *data);
    static void (*add)(const char *fileName, Callback callback, void *data);
    static void (*remove)(Callback callback, void *data);
    typedef const void *(*FetchNoCreate)(const char *fileName);
    typedef void (*Release)(const void *object);
    static void (*bindFetchReleaseFunctions)(const char *extension, FetchNoCreate fetch, Release release);
};

// ----------------------------------------------------------------------------------------------------------------------
class MeshGeneratorTemplate
{
    friend class MeshGeneratorTemplateList;
public:
    virtual int getDetailCount() const = 0;                                                         // vtable slot 1
    virtual const BasicMeshGeneratorTemplate *fetchBasicMeshGeneratorTemplate(int detailIndex) const = 0;   // slot 2 (returned fetched)
    virtual void preloadAssets() const = 0;                                                         // slot 3
    virtual void garbageCollect() const = 0;                                                        // slot 4
    virtual bool hasOnlyNonCollidableShaderTemplates() const;                                       // slot 6 (base: false)

    const CrcString &getName() const { return m_name; }
    void fetch() const { m_referenceCount.fetch_add(1); }                                           // the inline `inc [this+0x14]` (atomic here: see the deviation above)
    void release() const;                                                                           // under the list's critical section: see the deviation above
    int  getReferenceCount() const { return m_referenceCount.load(); }

protected:
    explicit MeshGeneratorTemplate(const CrcString &name);
    virtual ~MeshGeneratorTemplate();

private:
    MeshGeneratorTemplate();
    MeshGeneratorTemplate(const MeshGeneratorTemplate &);
    MeshGeneratorTemplate &operator=(const MeshGeneratorTemplate &);

    PersistentCrcString      m_name;               // +4
    mutable std::atomic<int> m_referenceCount;     // +0x14 (an int in the original; atomic here, the same 4 bytes)
};
SWG_PORTABLE_LAYOUT(sizeof(std::atomic<int>) == sizeof(int), "the reference count keeps the original's 4 bytes");

// ----------------------------------------------------------------------------------------------------------------------
class BasicMeshGeneratorTemplate : public MeshGeneratorTemplate
{
public:
    virtual int getDetailCount() const;                                                             // 1
    virtual const BasicMeshGeneratorTemplate *fetchBasicMeshGeneratorTemplate(int detailIndex) const;
    virtual MeshGenerator *createMeshGenerator() const = 0;                                         // slot 7 (returned fetched)

protected:
    explicit BasicMeshGeneratorTemplate(const CrcString &name);
};

// ----------------------------------------------------------------------------------------------------------------------
class MeshGenerator
{
public:
    typedef void (*ModificationHandler)(const void *context, MeshGenerator &meshGenerator);

    virtual int  getOcclusionLayer() const = 0;
    // The original takes a Skeleton&; the Skeleton instance class belongs to the skeletal appearance library, which implements SkeletonHardpointSink.
    virtual void applySkeletonModifications(SkeletonHardpointSink &skeleton) const = 0;
    // Original: addShaderPrimitives(Appearance&, lodIndex, CustomizationData*, TransformNameMap const&, OcclusionZoneSet const&, OcclusionZoneSet&, ShaderPrimitiveVector&).
    // The Appearance / ShaderPrimitive classes belong to the render libraries: the generated geometry is delivered through the sink.
    virtual void addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const TransformNameMap &transformNameMap,
                                     const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer,
                                     MeshShaderPrimitiveSink &sink) const = 0;
    virtual void setCustomizationData(CustomizationDataAccess *customizationData) = 0;
    virtual void addCustomizationVariables(CustomizationDataAccess &customizationData) const = 0;
    virtual bool isReadyForUse() const;                                                             // true
    // Original vtable slot 4 (pure virtual there; for the skeletal generator): an Appearance that shows just this generator on its first referenced
    // skeleton (a development helper).  The default builds nothing.
    virtual Appearance *createAppearance() const;

    void fetch() const { ++m_referenceCount; }
    void release() const;                                                                           // deleting at < 1
    int  getReferenceCount() const { return m_referenceCount; }
    const MeshGeneratorTemplate &getMeshGeneratorTemplate() const { return *m_meshGeneratorTemplate; }

    void registerModificationHandler(ModificationHandler handler, const void *context);
    void deregisterModificationHandler(ModificationHandler handler, const void *context);

protected:
    explicit MeshGenerator(const MeshGeneratorTemplate *meshGeneratorTemplate);                     // fetches the template
    virtual ~MeshGenerator();
    void signalModified();

private:
    struct ModificationHandlerInfo
    {
        ModificationHandler m_handler;
        const void         *m_context;
    };

    MeshGenerator();
    MeshGenerator(const MeshGenerator &);
    MeshGenerator &operator=(const MeshGenerator &);

    const MeshGeneratorTemplate         *m_meshGeneratorTemplate;     // +4
    mutable int                          m_referenceCount;            // +8
    std::vector<ModificationHandlerInfo> *m_modificationHandlers;     // +0xc (lazily allocated)
};

// ----------------------------------------------------------------------------------------------------------------------
class MeshGeneratorTemplateList
{
public:
    typedef MeshGeneratorTemplate *(*CreationFunction)(Iff *iff, const CrcString &name);

    static void install();
    static void remove();
    static bool isInstalled();
    static bool registerMeshGeneratorTemplate(Tag meshGeneratorTag, CreationFunction creationFunction, bool supportsAsynchronousLoading,
                                              const CrcString &fileExtension);
    static bool deregisterMeshGeneratorTemplate(Tag meshGeneratorTag);
    static const MeshGeneratorTemplate *fetch(const CrcString &filename);
    static const MeshGeneratorTemplate *fetch(Iff &iff);
    static void assignAsynchronousLoaderFunctions();
    static int  getTrackedTemplateCount();                                                           // test support

    // The original opens template files through the global TreeFile; this library is handed a file reader instead (SkelIff::setFileReader).
    static const MeshGeneratorTemplate *fetchNoCreate(const char *fileName);

private:
    friend class MeshGeneratorTemplate;
    static void stopTracking(const MeshGeneratorTemplate &meshGeneratorTemplate);
    // release's decrement and stopTracking under the critical section; true when the caller must delete the template
    static bool releaseReference(const MeshGeneratorTemplate &meshGeneratorTemplate);
    static const MeshGeneratorTemplate *fetch(const CrcString &filename, bool create);
    static const void *asynchronousLoaderFetchNoCreate(const char *fileName);
    static void asynchronousLoaderRelease(const void *meshGeneratorTemplate);
};

// ----------------------------------------------------------------------------------------------------------------------
class LodMeshGeneratorTemplate : public MeshGeneratorTemplate
{
public:
    static void install(bool allowLod0Skipping, const ConfigFile *config = nullptr);
    static void remove();
    static bool isInstalled();
    static bool getSkipL0();
    static void setSkipL0ForTesting(bool skip);

    virtual int getDetailCount() const;                                                              // min(4, size)
    virtual const BasicMeshGeneratorTemplate *fetchBasicMeshGeneratorTemplate(int detailIndex) const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;
    size_t getPathNameCount() const { return m_pathNames.size(); }
    const CrcLowerString &getPathName(size_t index) const { return *m_pathNames[index]; }

private:
    static MeshGeneratorTemplate *create(Iff *iff, const CrcString &filename);
    LodMeshGeneratorTemplate(Iff &iff, const CrcString &filename);
    virtual ~LodMeshGeneratorTemplate();
    void load_0000(Iff &iff);

    std::vector<std::unique_ptr<CrcLowerString> >           m_pathNames;            // +0x18
    mutable std::vector<const BasicMeshGeneratorTemplate *> m_meshGeneratorTemplates;   // +0x24
};

#endif
