// Material.cpp -- see Material.h.
#include "Material.h"
#include "Iff.h"
#include "ShaderHost.h"

#include <cstring>

namespace
{
    VectorArgb readColor(Iff &iff)   // four floats in a,r,g,b order
    {
        VectorArgb c;
        c.a = iff.read_float();
        c.r = iff.read_float();
        c.g = iff.read_float();
        c.b = iff.read_float();
        return c;
    }
}

const Material Material::defaultMaterial(VectorArgb(1.f, 1.f, 1.f, 1.f), VectorArgb(1.f, 1.f, 1.f, 1.f),
                                         VectorArgb(1.f, 0.f, 0.f, 0.f), VectorArgb(1.f, 0.f, 0.f, 0.f), 0.f);

Material::Material()
    : m_ambient(VectorArgb::solidWhite), m_diffuse(VectorArgb::solidWhite),
      m_emissive(VectorArgb::solidBlack), m_specular(VectorArgb::solidBlack), m_specularPower(0.f)
{
}

Material::Material(const VectorArgb &ambient, const VectorArgb &diffuse, const VectorArgb &emissive, const VectorArgb &specular, float specularPower)
    : m_ambient(ambient), m_diffuse(diffuse), m_emissive(emissive), m_specular(specular), m_specularPower(specularPower)
{
}

Material::Material(Iff &iff)
    : m_ambient(1.f, 0.f, 0.f, 0.f), m_diffuse(1.f, 0.f, 0.f, 0.f), m_emissive(1.f, 0.f, 0.f, 0.f), m_specular(1.f, 0.f, 0.f, 0.f), m_specularPower(0.f)
{
    load(iff);
}

Material::~Material() {}

void Material::load(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_STR("MATL"), "Material::load");
    m_ambient = readColor(iff);
    m_diffuse = readColor(iff);
    m_emissive = readColor(iff);
    m_specular = readColor(iff);
    m_specularPower = iff.read_float();
    iff.exitChunk();
}

bool Material::operator==(const Material &o) const
{
    return std::memcmp(this, &o, sizeof(Material)) == 0;
}
