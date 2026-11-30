// DetailAppearanceTemplate.h -- the level-of-detail description (.lod, IFF form 'DTLA'): up to eight child appearance templates (usually .msh), each with the
// distance range it is shown in, plus the radar / test / write shapes DPVS and the minimap use.
//
#ifndef SWG_CLIENT_OBJECT_DETAILAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECT_DETAILAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;
class IndexedTriangleList;
class Iff;
namespace DPVS { class Model; }

class DetailAppearanceTemplate : public AppearanceTemplate
{
public:
    struct DetailInfo
    {
        int                       index;                // +0
        char                     *name;                 // +4
        const AppearanceTemplate *appearanceTemplate;   // +8
        float                     nearDistance;         // +0xc
        float                     farDistance;          // +0x10
    };

    static void install(bool skipL0, const ConfigFile &config);
    static void remove();
    static bool getSkipL0();
    static AppearanceTemplate *create(const char *name, Iff *iff);

    DetailAppearanceTemplate(const char *name, Iff *iff);
    virtual ~DetailAppearanceTemplate();

    virtual Appearance *createAppearance() const;
    virtual void preloadAssets() const;

    int   getNumberOfDetails() const;
    const char *getDetailName(int index) const;
    const AppearanceTemplate *getDetailAppearanceTemplate(int index) const;    // NULL until fetched
    float getNearDistance(int index) const;
    float getFarDistance(int index) const;
    const DetailInfo &getDetailInfo(int index) const;                          // style element access
    void  fetchDetail(int index) const;                                        // loads the level's template when it is not loaded yet
    Appearance *createDetailAppearance(int index) const;
    const IndexedTriangleList *getRadarShape() const { return m_radarShape; }
    const IndexedTriangleList *getTestShape() const { return m_testShape; }
    const IndexedTriangleList *getWriteShape() const { return m_writeShape; }
    DPVS::Model *getTestModel() const;
    DPVS::Model *peekTestModel() const { return m_testModel; }
    void  setTestModel(DPVS::Model *model) const;
    DPVS::Model *getWriteModel() const { return m_writeModel; }
    bool  getUsePivotPoint() const { return m_usePivotPoint; }

private:
    DetailAppearanceTemplate();
    DetailAppearanceTemplate(const DetailAppearanceTemplate &);
    DetailAppearanceTemplate &operator=(const DetailAppearanceTemplate &);

    DetailInfo *findDetail(int index) const;
    void loadDetails(Iff &iff);                                                // chunk INFO, form DATA
    void fixNearDistances();
    void adjustOverlaps();
    void loadRadar(Iff &iff);
    void loadTest(Iff &iff);
    void loadWrite(Iff &iff);
    void load(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void load_0005(Iff &iff);
    void load_0006(Iff &iff);
    void load_0007(Iff &iff);
    void finishLoad(bool extentFromAppr);
    void loadPivot(Iff &iff);

    std::vector<DetailInfo>   *m_details;        // +0x20
    IndexedTriangleList       *m_radarShape;     // +0x24
    IndexedTriangleList       *m_testShape;      // +0x28
    IndexedTriangleList       *m_writeShape;     // +0x2c
    mutable DPVS::Model       *m_testModel;      // +0x30
    DPVS::Model               *m_writeModel;     // +0x34
    bool                       m_usePivotPoint;  // +0x38
};

SWG_ORIGINAL_LAYOUT(sizeof(DetailAppearanceTemplate::DetailInfo) == 0x14, "DetailInfo is 0x14 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(DetailAppearanceTemplate) == 0x3c, "DetailAppearanceTemplate is 0x3c bytes (allocation size)");

#endif
