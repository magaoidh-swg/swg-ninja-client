// DetailAppearance.cpp -- see DetailAppearance.h.
#include "DetailAppearance.h"

#include "AlterResult.h"
#include "AlterScheduler.h"
#include "AppearanceAccess.h"
#include "AxialBox.h"
#include "BoxExtent.h"
#include "ClientObjectServices.h"
#include "DetailAppearanceTemplate.h"
#include "ExtentList.h"
#include "LocalMachineOptionManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "Vector.h"
#include "X87Precision.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/Texture.h"

#include <cmath>

namespace
{
    bool  s_forceLowDetailLevels;
    bool  s_forceHighDetailLevels;
    float s_detailLevelBias = 1.0f;   // initialised to 1.0 in the image
    bool  s_fadeInEnabled = true;
    bool  s_crossFadeEnabled = true;
    bool  s_unused0, s_unused1, s_unused2;   // written but never read in the original
    // Two more switches are constants in the original: the "stretch" switch (initialised to 1, never written) and one that stays 0.

    const uint32_t TAG_0000 = 0x30303030;

    inline void setDpvsVisible(Appearance *level, bool visible)
    {
        ClientObjectDpvs::setProperty(AppearanceDpvsAccess::get(level), 0, visible);       // DPVS::Object::set(object, 0, visible)
    }
}

// the options machinery (LocalMachineOptionManager) overrides the configured values with the player's saved options
void DetailAppearance::install()
{
    s_detailLevelBias = ClientObjectConfig::getDetailLevelBias();
    LocalMachineOptionManager::registerOption(s_forceLowDetailLevels, ClientObjectConfig::getSection(), "forceLowDetailLevels");
    LocalMachineOptionManager::registerOption(s_forceHighDetailLevels, ClientObjectConfig::getSection(), "forceHighDetailLevels");
    LocalMachineOptionManager::registerOption(s_detailLevelBias, ClientObjectConfig::getSection(), "detailLevelBias");
    LocalMachineOptionManager::registerOption(s_fadeInEnabled, ClientObjectConfig::getSection(), "fadeInEnabled");
    LocalMachineOptionManager::registerOption(s_crossFadeEnabled, ClientObjectConfig::getSection(), "crossFadeEnabled");
    if (Graphics::getShaderCapability() < 0x101)
    {
        s_fadeInEnabled = false;
        s_crossFadeEnabled = false;
    }
}

void DetailAppearance::remove()
{
}

void DetailAppearance::setForceLowDetailLevels(bool force) { s_forceLowDetailLevels = force; }
void DetailAppearance::setForceHighDetailLevels(bool force) { s_forceHighDetailLevels = force; }
bool DetailAppearance::getForceLowDetailLevels() { return s_forceLowDetailLevels; }
bool DetailAppearance::getForceHighDetailLevels() { return s_forceHighDetailLevels; }
void DetailAppearance::setDetailLevelBias(float bias) { s_detailLevelBias = bias; }
float DetailAppearance::getDetailLevelBias() { return s_detailLevelBias; }
void DetailAppearance::setDisableDetailLevelSelection0(bool value) { s_unused0 = value; }
void DetailAppearance::setDisableDetailLevelSelection1(bool value) { s_unused1 = value; }
void DetailAppearance::setDisableDetailLevelSelection2(bool value) { s_unused2 = value; }
bool DetailAppearance::getFadeInEnabled() { return s_fadeInEnabled; }
bool DetailAppearance::getCrossFadeEnabled() { return s_crossFadeEnabled; }

void DetailAppearance::setFadeInEnabled(bool enabled)
{
    s_fadeInEnabled = enabled;
    if (Graphics::getShaderCapability() < 0x101)
        s_fadeInEnabled = false;
}

void DetailAppearance::setCrossFadeEnabled(bool enabled)
{
    s_crossFadeEnabled = enabled;
    if (Graphics::getShaderCapability() < 0x101)
        s_crossFadeEnabled = false;
}

DetailAppearance::DetailAppearance(const DetailAppearanceTemplate *appearanceTemplate)
: Appearance(appearanceTemplate),
  m_numberOfLevels(0),
  m_textureTag(TAG_0000),
  m_texture(nullptr),
  m_shadowBlobAllowed(false),
  m_dpvsObject(nullptr),
  m_levelLocked(false),
  m_framesWaiting(0),
  m_currentLevel(-1),
  m_nextLevel(-1),
  m_customizationData(nullptr),
  m_fade(0.0f)
{
    for (int i = 0; i < MAXIMUM_LEVELS; ++i)
    {
        m_levels[i] = nullptr;
        m_textureSet[i] = false;
        m_shadowBlobSet[i] = false;
    }

    int levels = appearanceTemplate->getNumberOfDetails();
    if (levels > MAXIMUM_LEVELS)
        levels = MAXIMUM_LEVELS;
    m_numberOfLevels = levels;

    getLevel(0);
    if (ClientObjectHost::get().dataLintIsEnabled() || ClientObjectConfig::getPreloadDetailLevels())    // DataLint::isEnabled
    {
        for (int i = 1; i < levels; ++i)
            getLevel(i);
    }

    DPVS::Model *const emptyModel = ClientObjectDpvs::getEmptyModel();
    m_dpvsObject = ClientObjectDpvs::createObject(this, emptyModel);
    ClientObjectDpvs::release(emptyModel);

    DPVS::Model *const testModel = createTestModel(appearanceTemplate);
    ClientObjectDpvs::setTestModel(m_dpvsObject, testModel);
    ClientObjectDpvs::release(testModel);
    ClientObjectDpvs::setProperty(m_dpvsObject, 6, true);                                                // DPVS::Object::set(object, 6, true)
    ClientObjectDpvs::setProperty(m_dpvsObject, 1, false);
}

DetailAppearance::~DetailAppearance()
{
    for (int i = 0; i < m_numberOfLevels; ++i)
    {
        delete m_levels[i];
        m_levels[i] = nullptr;
    }
    if (m_texture)
    {
        m_texture->release();
        m_texture = nullptr;
    }
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

const DetailAppearanceTemplate *DetailAppearance::getDetailAppearanceTemplate() const
{
    return static_cast<const DetailAppearanceTemplate *>(getAppearanceTemplate());
}

int DetailAppearance::getNumberOfLevels() const
{
    return getDetailAppearanceTemplate()->getNumberOfDetails();
}

// the shared test model of the template; built from the extent of level 0 (or a unit box) on first use
DPVS::Model *DetailAppearance::createTestModel(const DetailAppearanceTemplate *appearanceTemplate)
{
    if (!appearanceTemplate)
        return nullptr;
    DPVS::Model *model = appearanceTemplate->getTestModel();
    if (!model)
    {
        const Extent *extent = getLevel(0)->getExtent();                                                // Appearance slot 5
        if (!extent)
        {
            // no extent anywhere: a box of +-1 in every direction
            BoxExtent *const box = new BoxExtent(AxialBox(Vector(-Vector::xyz111.x, -Vector::xyz111.y, -Vector::xyz111.z), Vector::xyz111));
            extent = box;
            setExtent(ObjectExternals::hooks().extentFetch(extent));
        }
        const_cast<DetailAppearanceTemplate *>(appearanceTemplate)->setExtent(ObjectExternals::hooks().extentFetch(extent));
        const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(extent);
        model = boxExtent ? ClientObjectDpvs::createBoxModel(boxExtent->getBox())
                          : ClientObjectDpvs::createBoxModel(extent->getBoundingBox());
        appearanceTemplate->setTestModel(model);
    }
    return model;
}

Appearance *DetailAppearance::getLevel(int index) const
{
    if (!m_levels[index])
    {
        Appearance *const level = getDetailAppearanceTemplate()->createDetailAppearance(index);
        m_levels[index] = level;
        Object *const owner = const_cast<Object *>(getOwner());
        level->setOwner(owner);                                                                         // slot 10
        if (owner && owner->isInWorld())
            level->addToWorld();                                                                        // slot 20
        DPVS::Object *const levelDpvsObject = AppearanceDpvsAccess::get(level);                         // slot 44
        if (levelDpvsObject)
        {
            ClientObjectDpvs::setVisibilityParent(levelDpvsObject, m_dpvsObject);
            ClientObjectDpvs::setProperty(levelDpvsObject, 0, false);
        }
        level->setCustomizationData(m_customizationData);                                               // slot 11
        if (owner && AlterScheduler::findObject(owner))
            owner->scheduleForAlter();                                                                  // Object slot 15
    }
    return m_levels[index];
}

int DetailAppearance::chooseNextLevel() const
{
    if (m_numberOfLevels == 0)
        return -1;
    if (m_levelLocked)
        return m_currentLevel;
    if (s_forceLowDetailLevels)
        return getLevel(0)->isLoaded() ? 0 : -1;

    const DetailAppearanceTemplate *const appearanceTemplate = getDetailAppearanceTemplate();
    int count = appearanceTemplate->getNumberOfDetails();
    if (count > m_numberOfLevels)
        count = m_numberOfLevels;                // (the original indexes the eight-element level array with the template's count)

    if (s_forceHighDetailLevels)
        return getLevel(count - 1)->isLoaded() ? count - 1 : -1;

    // distance between the camera and the appearance (its bounding sphere center, or the transform's origin when the template uses a pivot point).
    // The original's x87 evaluation order is kept: every product / sum is rounded to the
    // precision control (X87Precision.h), the world position and dx are stored as floats, dy / dz and the sum of squares stay in registers.
    const X87::Rounder rd;
    const Transform &transform = getTransform_w();
    float x, y, z;
    if (!appearanceTemplate->getUsePivotPoint())
    {
        const Sphere *const sphere = getSphere();
        const Vector center = sphere ? sphere->getCenter() : Vector::zero;
        const float (*m)[4] = transform.matrix;
        x = static_cast<float>(rd(rd(rd(rd(static_cast<double>(m[0][2]) * center.z) + rd(static_cast<double>(m[0][1]) * center.y)) + rd(static_cast<double>(m[0][0]) * center.x)) + m[0][3]));
        y = static_cast<float>(rd(rd(rd(rd(static_cast<double>(m[1][2]) * center.z) + rd(static_cast<double>(m[1][0]) * center.x)) + rd(static_cast<double>(m[1][1]) * center.y)) + m[1][3]));
        z = static_cast<float>(rd(rd(rd(rd(static_cast<double>(m[2][2]) * center.z) + rd(static_cast<double>(m[2][0]) * center.x)) + rd(static_cast<double>(m[2][1]) * center.y)) + m[2][3]));
    }
    else
    {
        x = transform.matrix[0][3];
        y = transform.matrix[1][3];
        z = transform.matrix[2][3];
    }

    Vector cameraPosition = Vector::zero;
    if (ShaderPrimitiveSorter::hasCurrentCamera())          // the original dereferences unconditionally
        cameraPosition = ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w().getPosition_p();
    const float dx = cameraPosition.x - x;                                               // stored ([ebp-0x10])
    const double dy = rd(static_cast<double>(cameraPosition.y) - y);
    const double dz = rd(static_cast<double>(cameraPosition.z) - z);
    const float distance = static_cast<float>(rd(std::sqrt(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(static_cast<double>(dx) * dx)))));

    int level = m_currentLevel;
    if (level < 0)
        level = 0;
    int direction = 0;
    const float bias = s_detailLevelBias;
    const float stretch = ClientObjectConfig::getDetailLevelStretch();
    for (;;)
    {
        bool done = false;
        for (;;)
        {
            const float nearDistance = appearanceTemplate->getNearDistance(level);
            // the stretch, is always set: the sum and its product with the bias stay in registers
            const double farDistance = rd(static_cast<double>(stretch) + appearanceTemplate->getFarDistance(level));
            // fcompp / test ah,0x41: "not greater" -- an unordered compare (NaN) takes this branch, as in the original
            if (!(static_cast<double>(distance) > rd(static_cast<double>(bias) * farDistance)))
            {
                if (!(rd(static_cast<double>(bias) * nearDistance) > distance) || direction == -1)
                {
                    done = true;
                    break;
                }
                // closer than this level starts: use the next, more detailed, one
                level = level + 1;
                if (level >= count)
                {
                    level = count - 1;
                    done = true;
                    break;
                }
                direction = 1;
                continue;
            }
            if (direction == 1)
            {
                done = true;
                break;
            }
            level = level - 1;
            if (level < 0)
            {
                level = 0;
                done = true;
                break;
            }
            direction = -1;
        }
        if (done)
            break;
    }

    // the chosen level must be loaded; otherwise take the closest loaded one (lower index first)
    Appearance *chosen = getLevel(level);
    if (!chosen->isLoaded())
    {
        const int levels = count;
        if (levels < 2)
            return -1;
        for (int step = 1; step < levels; ++step)
        {
            const int lower = level - step;
            Appearance *const lowerLevel = (lower >= 0) ? m_levels[lower] : nullptr;
            if (lowerLevel && lowerLevel->isLoaded())
                return level - step;
            const int higher = level + step;
            Appearance *const higherLevel = (higher < levels) ? m_levels[higher] : nullptr;
            if (higherLevel && higherLevel->isLoaded())
                return level + step;
        }
        return -1;
    }
    return level;
}

bool DetailAppearance::isLoaded() const
{
    return getLevel(0)->isLoaded();
}

bool DetailAppearance::implementsCollide() const
{
    return true;
}

const Extent *DetailAppearance::getExtent() const
{
    return getAppearanceTemplate()->getExtent();
}

DPVS::Object *DetailAppearance::getDpvsObject() const
{
    return m_dpvsObject;
}

const IndexedTriangleList *DetailAppearance::getRadarShape() const
{
    return getDetailAppearanceTemplate()->getRadarShape();
}

void *DetailAppearance::asDetailAppearance() { return this; }
const void *DetailAppearance::asDetailAppearance() const { return this; }

void DetailAppearance::setShadowBlobAllowed()
{
    Appearance::setShadowBlobAllowed();
    m_shadowBlobAllowed = true;
}

void DetailAppearance::setOwner(Object *newOwner)
{
    Appearance::setOwner(newOwner);
    for (int i = 0; i < m_numberOfLevels; ++i)
        if (m_levels[i])
            m_levels[i]->setOwner(newOwner);
}

void DetailAppearance::setCustomizationData(CustomizationData *customizationData)
{
    m_customizationData = customizationData;
    for (int i = 0; i < m_numberOfLevels; ++i)
        if (m_levels[i])
            m_levels[i]->setCustomizationData(customizationData);
}

void DetailAppearance::addCustomizationVariables(CustomizationData &customizationData) const
{
    Appearance *const level = getLevel(0);
    if (level)
        level->addCustomizationVariables(customizationData);
}

void DetailAppearance::addToWorld()
{
    Appearance::addToWorld();
    m_fade = 0.0f;
    m_currentLevel = -1;
    ClientObjectDpvs::setWriteModel(m_dpvsObject, nullptr);
    for (int i = 0; i < m_numberOfLevels; ++i)
    {
        Appearance *const level = m_levels[i];
        if (level)
        {
            level->addToWorld();
            setDpvsVisible(level, false);
        }
    }
}

void DetailAppearance::removeFromWorld()
{
    Appearance::removeFromWorld();
    for (int i = 0; i < m_numberOfLevels; ++i)
    {
        Appearance *const level = m_levels[i];
        if (level)
        {
            setDpvsVisible(level, false);
            level->removeFromWorld();
        }
    }
    m_fade = 0.0f;
    m_currentLevel = -1;
}

// pick the next level (once) and place the current / next level at the appearance's transform
void DetailAppearance::preRender() const
{
    if (!m_levelLocked && m_nextLevel == -1)    // and, which is never set
    {
        m_nextLevel = chooseNextLevel();
        if (m_nextLevel == m_currentLevel)
            m_nextLevel = -1;
        else
        {
            m_fade = 0.0f;
            Object *const owner = const_cast<Object *>(getOwner());
            if (owner)
                owner->scheduleForAlter();                                                              // Object slot 15
        }
    }
    if (m_currentLevel > -1)
    {
        Appearance *const level = getLevel(m_currentLevel);
        if (level)
            level->setTransform_w(getTransform_w());
    }
    if (m_nextLevel > -1)
    {
        Appearance *const level = getLevel(m_nextLevel);
        if (level)
            level->setTransform_w(getTransform_w());
    }
}

// render only the level matching the distance (used by object lists drawing with a different camera)
void DetailAppearance::objectListCameraRender() const
{
    const int index = chooseNextLevel();
    if (index > -1)
    {
        Appearance *const level = m_levels[index];
        if (m_texture && !m_textureSet[index])
        {
            m_textureSet[index] = true;
            level->setTexture(m_textureTag, *m_texture);                                                // slot 25
        }
        if (m_shadowBlobAllowed && !m_shadowBlobSet[index])
        {
            m_shadowBlobSet[index] = true;
            level->setShadowBlobAllowed();                                                              // slot 26
        }
        Appearance *const chosen = getLevel(index);
        chosen->setTransform_w(getTransform_w());
        chosen->setAlpha(false, 0.0f, false, 0.0f);                                                     // slot 9
        chosen->objectListCameraRender();                                                               // slot 24
    }
}

void DetailAppearance::setTexture(uint32_t tag, const Texture &texture)
{
    if (m_texture)
    {
        m_texture->release();
        m_texture = nullptr;
    }
    m_textureTag = tag;
    m_texture = &texture;
    texture.fetch();
    for (int i = 0; i < m_numberOfLevels; ++i)
        m_textureSet[i] = false;
    if (m_currentLevel > -1)
    {
        m_textureSet[m_currentLevel] = true;
        m_levels[m_currentLevel]->setTexture(m_textureTag, *m_texture);
    }
}

bool DetailAppearance::collide(const Vector &start_o, const Vector &end_o, const void *collideParametersPointer, void *collisionInfoPointer) const
{
    const CollideParameters &collideParameters = *static_cast<const CollideParameters *>(collideParametersPointer);
    int index;
    if (collideParameters.getQuality() == CollideParameters::Q_low)
        index = 0;
    else if (collideParameters.getQuality() == CollideParameters::Q_medium)
        index = 0;
    else
    {
        // only Q_high (0) uses the current level; any other quality value returns false
        if (m_currentLevel == -1 || collideParameters.getQuality() != CollideParameters::Q_high)
            return false;
        index = m_currentLevel;
    }
    return getLevel(index)->collide(start_o, end_o, collideParametersPointer, collisionInfoPointer);   // slot 3
}

AxialBox DetailAppearance::getTangibleExtent() const
{
    if (m_currentLevel != -1)
    {
        Appearance *const level = getLevel(m_currentLevel);
        if (level)
            return level->getTangibleExtent();                                                          // slot 7
    }
    return AxialBox();
}

float DetailAppearance::alter(float time)
{
    float result = Appearance::alter(time);
    for (int i = 0; i < m_numberOfLevels; ++i)
        if (m_levels[i])
            AlterResult::incorporateAlterResult(result, m_levels[i]->alter(time));

    DPVS::Model *writeModel;
    if (m_nextLevel < 0)
    {
        if (m_currentLevel != -1)
            return result;
        // nothing shown yet: wait a few frames, then show level 0 as soon as it is loaded
        result = 0.0f;
        ++m_framesWaiting;
        if (m_framesWaiting < 3)
            return result;
        Appearance *const level = getLevel(0);
        if (!level || !level->isLoaded())
            return result;
        m_currentLevel = 0;
        setDpvsVisible(level, true);
        level->setAlpha(false, 0.0f, false, 0.0f);
        if (m_texture && !m_textureSet[m_currentLevel])
        {
            m_textureSet[m_currentLevel] = true;
            level->setTexture(m_textureTag, *m_texture);
        }
        if (m_shadowBlobAllowed && !m_shadowBlobSet[m_currentLevel])
        {
            m_shadowBlobSet[m_currentLevel] = true;
            level->setShadowBlobAllowed();
        }
        writeModel = getDetailAppearanceTemplate()->getWriteModel();
    }
    else
    {
        result = 0.0f;
        if (m_fade == 0.0f)
            time = 1e-05f;
        const int next = m_nextLevel;
        if (m_texture && !m_textureSet[next])
        {
            m_textureSet[next] = true;
            m_levels[next]->setTexture(m_textureTag, *m_texture);
        }
        if (m_shadowBlobAllowed && !m_shadowBlobSet[next])
        {
            m_shadowBlobSet[next] = true;
            m_levels[next]->setShadowBlobAllowed();
        }

        if (m_currentLevel > -1)
        {
            Appearance *const oldLevel = m_levels[m_currentLevel];
            Appearance *const newLevel = m_levels[m_nextLevel];
            if (m_fade == 0.0f)
                setDpvsVisible(newLevel, true);
            if (s_crossFadeEnabled)
            {
                if (m_fade < 0.5f)
                {
                    oldLevel->setAlpha(false, 1.0f, true, 1.0f - m_fade);
                    newLevel->setAlpha(true, m_fade + m_fade, true, m_fade);
                    m_fade = time + m_fade;
                    return result;
                }
                if (m_fade < 1.0f)
                {
                    oldLevel->setAlpha(true, 1.0f - ((m_fade - 0.5f) + (m_fade - 0.5f)), true, 1.0f - m_fade);
                    newLevel->setAlpha(false, 1.0f, true, m_fade);
                    m_fade = time + m_fade;
                    return result;
                }
            }
            setDpvsVisible(oldLevel, false);
            oldLevel->setAlpha(false, 0.0f, false, 0.0f);
            setDpvsVisible(newLevel, true);
            newLevel->setAlpha(false, 0.0f, false, 0.0f);
            m_currentLevel = m_nextLevel;
            m_nextLevel = -1;
            m_fade = 0.0f;
            return result;
        }

        Appearance *const newLevel = m_levels[m_nextLevel];
        if (m_fade == 0.0f)
            setDpvsVisible(newLevel, true);
        if (s_fadeInEnabled && m_fade < 1.0f)
        {
            newLevel->setAlpha(true, m_fade, true, m_fade);
            m_fade = time + m_fade;
            return result;
        }
        newLevel->setAlpha(false, 0.0f, false, 0.0f);
        m_currentLevel = m_nextLevel;
        m_nextLevel = -1;
        m_fade = 0.0f;
        writeModel = getDetailAppearanceTemplate()->getWriteModel();
    }
    if (writeModel)
        ClientObjectDpvs::setWriteModel(m_dpvsObject, writeModel);
    return result;
}
