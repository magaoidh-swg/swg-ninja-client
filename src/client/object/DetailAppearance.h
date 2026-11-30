// DetailAppearance.h -- the level-of-detail appearance: owns up to eight child appearances (created on demand from the DetailAppearanceTemplate), chooses the one
// matching the distance to the camera and fades between the old and the new level.
//
#ifndef SWG_CLIENT_OBJECT_DETAILAPPEARANCE_H
#define SWG_CLIENT_OBJECT_DETAILAPPEARANCE_H

#include "Appearance.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class DetailAppearanceTemplate;
class Texture;
namespace DPVS { class Model; class Object; }

class DetailAppearance : public Appearance
{
public:
    enum { MAXIMUM_LEVELS = 8 };

    static void install();
    static void remove();
    static void setForceLowDetailLevels(bool force);
    static void setForceHighDetailLevels(bool force);
    static void setDetailLevelBias(float bias);
    static float getDetailLevelBias();
    static void setDisableDetailLevelSelection0(bool value);
    static void setDisableDetailLevelSelection1(bool value);
    static void setDisableDetailLevelSelection2(bool value);
    static bool getFadeInEnabled();
    static void setFadeInEnabled(bool enabled);                        // forced off when the shader capability is below 0x101
    static bool getCrossFadeEnabled();
    static void setCrossFadeEnabled(bool enabled);
    static bool getForceLowDetailLevels();
    static bool getForceHighDetailLevels();

    explicit DetailAppearance(const DetailAppearanceTemplate *appearanceTemplate);
    virtual ~DetailAppearance();

    virtual bool isLoaded() const;
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual bool implementsCollide() const;
    virtual const Extent *getExtent() const;
    virtual AxialBox getTangibleExtent() const;
    virtual float alter(float time);
    virtual void setOwner(Object *newOwner);
    virtual void setCustomizationData(CustomizationData *customizationData);
    virtual void addCustomizationVariables(CustomizationData &customizationData) const;
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void preRender() const;
    virtual void objectListCameraRender() const;
    virtual void setTexture(uint32_t tag, const Texture &texture);
    virtual void setShadowBlobAllowed();
    virtual const IndexedTriangleList *getRadarShape() const;
    virtual void *asDetailAppearance();
    virtual const void *asDetailAppearance() const;

    const DetailAppearanceTemplate *getDetailAppearanceTemplate() const;
    int  getNumberOfLevels() const;                                    // the template's count
    int  getCurrentLevel() const { return m_currentLevel; }
    int  getNextLevel() const { return m_nextLevel; }
    float getFade() const { return m_fade; }
    void setLevelLocked(bool locked) { m_levelLocked = locked; }
    Appearance *getLevelIfCreated(int index) const { return m_levels[index]; }
    int  getCreatedLevelLimit() const { return m_numberOfLevels; }

    Appearance *getLevel(int index) const;                             // creates the level on first use
    int  chooseNextLevel() const;                                      // -1 when no level can be shown

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    DetailAppearance();
    DetailAppearance(const DetailAppearance &);
    DetailAppearance &operator=(const DetailAppearance &);

    DPVS::Model *createTestModel(const DetailAppearanceTemplate *appearanceTemplate);

    // mutable: getLevel() creates levels from const member functions (preRender / objectListCameraRender), like the original
    mutable int          m_numberOfLevels;                  // +0x54
    mutable Appearance  *m_levels[MAXIMUM_LEVELS];          // +0x58
    mutable bool         m_textureSet[MAXIMUM_LEVELS];      // +0x78
    uint32_t             m_textureTag;                      // +0x80
    const Texture       *m_texture;                         // +0x84
    mutable bool         m_shadowBlobSet[MAXIMUM_LEVELS];   // +0x88
    bool                 m_shadowBlobAllowed;               // +0x90
    DPVS::Object        *m_dpvsObject;                      // +0x94
    bool                 m_levelLocked;                     // +0x98
    signed char          m_framesWaiting;                   // +0x99
    mutable int          m_currentLevel;                    // +0x9c
    mutable int          m_nextLevel;                       // +0xa0
    CustomizationData   *m_customizationData;               // +0xa4
    mutable float        m_fade;                            // +0xa8
};

SWG_ORIGINAL_LAYOUT(sizeof(DetailAppearance) == 0xac, "DetailAppearance is 0xac bytes (allocation size)");

#endif
