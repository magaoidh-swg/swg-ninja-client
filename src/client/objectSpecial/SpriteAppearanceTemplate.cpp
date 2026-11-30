// SpriteAppearanceTemplate.cpp -- see SpriteAppearanceTemplate.h.
#include "SpriteAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "BoxExtent.h"
#include "ClientObjectIff.h"
#include "ExtentList.h"
#include "ExitChain.h"
#include "FileName.h"
#include "Fatal.h"
#include "Iff.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SpecialSupport.h"
#include "SpriteAppearance.h"

namespace
{
    const Tag TAG_QUAD = TAG(Q, U, A, D);
    const Tag TAG_SPRT = TAG(S, P, R, T);
    const Tag TAG_0000 = TAG(0, 0, 0, 0);

    bool s_installed;
}

void SpriteAppearanceTemplate::install()
{
    s_installed = true;
    AppearanceTemplateList::assignBinding(TAG_QUAD, &SpriteAppearanceTemplate::create);
    AppearanceTemplateList::assignBinding(TAG_SPRT, &SpriteAppearanceTemplate::create);
    ExitChain::add(&SpriteAppearanceTemplate::remove, "SpriteAppearanceTemplate::remove", 0, false);
}

void SpriteAppearanceTemplate::remove()
{
    s_installed = false;
    AppearanceTemplateList::removeBinding(TAG_QUAD);
    AppearanceTemplateList::removeBinding(TAG_SPRT);
}

bool SpriteAppearanceTemplate::isInstalled() { return s_installed; }

AppearanceTemplate *SpriteAppearanceTemplate::create(const char *fileName, Iff *iff) { return new SpriteAppearanceTemplate(fileName, iff); }

SpriteAppearanceTemplate::SpriteAppearanceTemplate(const char *fileName, Iff *iff)
: AppearanceTemplate(fileName),
  m_center(0.0f, 0.0f, 0.0f),
  m_radius(0.0f),
  m_color(1.0f, 0.0f, 0.0f, 0.0f),               // the bytes written by the constructor: 0, 0x3f800000, 0, 0, 0 (VectorArgb a first)
  m_shaderTemplate(nullptr)
{
    load(iff);
}

SpriteAppearanceTemplate::~SpriteAppearanceTemplate()
{
    m_shaderTemplate->release();
}

Appearance *SpriteAppearanceTemplate::createAppearance() const
{
    return new SpriteAppearance(this, m_center, m_radius, m_shaderTemplate->fetchModifiableShader(), m_color);
}

void SpriteAppearanceTemplate::load(Iff *iff)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    ClientObjectIff::requireForm(*iff, iff->getCurrentName() == TAG_QUAD ? TAG_QUAD : TAG_SPRT);
    if (iff->getCurrentName() == TAG_0000)
        load_0000(iff);
    else
        Fatal("SpriteAppearanceTemplate::load - unsupported format");
    iff->exitForm();

    // the extent: a box of half the cube around the sphere (the intermediates that the original stores as floats are noted)
    BoxExtent *const extent = new BoxExtent();
    const double r = m_radius;
    const float minX = f(rd(rd(d(m_center.x) - r) * 0.5f));
    const float minY = f(rd(rd(d(m_center.y) - r) * 0.5f));
    const float minZ = f(rd(d(f(rd(d(m_center.z) - r))) * 0.5f));                                // c.z - r is stored first
    const float maxX = f(rd(rd(r + d(m_center.x)) * 0.5f));
    const float maxY = f(rd(d(f(rd(r + d(m_center.y)))) * 0.5f));                                // r + c.y is stored first
    const float maxZ = f(rd(d(f(rd(r + d(m_center.z)))) * 0.5f));                                // r + c.z is stored first
    extent->setBoxKeepSphere(AxialBox(Vector(minX, minY, minZ), Vector(maxX, maxY, maxZ)));
    extent->calculateCenterAndRadius();
    setExtent(ExtentList::fetch(extent));
}

void SpriteAppearanceTemplate::load_0000(Iff *iff)
{
    ClientObjectIff::requireChunk(*iff, TAG_0000);
    const float x = iff->read_float();
    const float y = iff->read_float();
    const float z = iff->read_float();
    m_center = Vector(x, y, z);
    m_radius = iff->read_float();
    const float a = iff->read_float();
    const float r = iff->read_float();
    const float g = iff->read_float();
    const float b = iff->read_float();
    m_color = VectorArgb(a, r, g, b);
    const std::string shaderName = iff->read_string();
    const FileName fileName(FileName::P_shader, shaderName.substr(0, 99).c_str(), nullptr);
    m_shaderTemplate = ShaderTemplateList::fetch(fileName.getString());
    iff->exitChunk();
}
