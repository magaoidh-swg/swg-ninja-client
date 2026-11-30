// MeshAppearanceTemplate.h -- the shared description of a static mesh (.msh, IFF form 'MESH'): a ShaderPrimitiveSetTemplate (the drawable part),
// a bounding sphere, the AppearanceTemplate extents / hardpoints / floor name and the DPVS test model.  The heavy data (primitive set template, test model, shadow
// volume) lives only while at least one MeshAppearance exists; the next createAppearance() loads it again from the file.
//
#ifndef SWG_CLIENT_OBJECT_MESHAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECT_MESHAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Sphere.h"
#include "Tag.h"
#include "Vector.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;
class Iff;
class MeshAppearance;
class ShaderPrimitiveSetTemplate;
namespace DPVS { class Model; }

class MeshAppearanceTemplate : public AppearanceTemplate
{
public:
    static void install(const ConfigFile &config);                             // assignBinding 'MESH', crash text, config keys, ExitChain
    static void remove();                                                      // removes the crash report text
    static void setDisableShadowVolumeStreamerDetector(bool disable);          // never read in the image
    static AppearanceTemplate *create(const char *name, Iff *iff);
    static const char *getCrashReportText();                                   // "MeshAppearanceTemplate: <name>\n" while loading

    MeshAppearanceTemplate(const char *name, Iff *iff);
    virtual ~MeshAppearanceTemplate();

    virtual Appearance *createAppearance() const;
    virtual void garbageCollect() const;
    virtual ShaderPrimitiveSetTemplate *getShaderPrimitiveSetTemplate();
    virtual const ShaderPrimitiveSetTemplate *getShaderPrimitiveSetTemplate() const;

    const Sphere &getSphere() const { return m_sphere; }
    DPVS::Model *getTestModel() const { return m_testModel; }
    int  getDataReferenceCount() const { return m_dataReferenceCount; }
    bool isLoadRequested() const { return m_loadRequested; }
    bool hasPendingAppearances() const { return m_appearances != nullptr; }

    void incrementDataReference();
    void decrementDataReference();
    void removeAppearance(MeshAppearance *appearance);                         // swap with the last entry; bug-compatible when not found
    void prepareShadowVolume(MeshAppearance *appearance, bool usesVertexShader);
    void renderShadowBlob(const Vector &position_o, float radius) const;
    void deleteFloorTriangles() const;

    // the asynchronous loader callback target / the synchronous load
    void loadFromFile();
    static void loadFromFileCallback(void *data);

private:
    MeshAppearanceTemplate();
    MeshAppearanceTemplate(const MeshAppearanceTemplate &);
    MeshAppearanceTemplate &operator=(const MeshAppearanceTemplate &);

    void load(Iff &iff);                                                       // hides AppearanceTemplate::load, which it calls for 0004 / 0005
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void load_0005(Iff &iff);
    void loadSphere(Iff &iff);
    void loadVersionedSphereAndPrimitives(Iff &iff, Tag version);              // the common body of 0002 / 0003

    int                          m_dataReferenceCount;           // +0x20
    bool                         m_loadRequested;                // +0x24
    Sphere                       m_sphere;                       // +0x28
    ShaderPrimitiveSetTemplate  *m_shaderPrimitiveSetTemplate;   // +0x38
    DPVS::Model                 *m_testModel;                    // +0x3c
    void                        *m_shadowVolume;                 // +0x40
    std::vector<MeshAppearance *> *m_appearances;                // +0x44
};

SWG_ORIGINAL_LAYOUT(sizeof(MeshAppearanceTemplate) == 0x48, "MeshAppearanceTemplate is 0x48 bytes (allocation size)");

#endif
