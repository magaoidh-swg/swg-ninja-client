// Material.h -- fixed-function style material: four ARGB colours + specular power.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_MATERIAL_H
#define SWG_CLIENT_GRAPHICS_SHADER_MATERIAL_H

#include "Colors.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

class Material
{
public:
    static const Material defaultMaterial;

    Material();
    Material(const VectorArgb &ambient, const VectorArgb &diffuse, const VectorArgb &emissive, const VectorArgb &specular, float specularPower);
    explicit Material(Iff &iff);
    ~Material();

    void load(Iff &iff);

    const VectorArgb &getAmbientColor() const { return m_ambient; }
    const VectorArgb &getDiffuseColor() const { return m_diffuse; }
    const VectorArgb &getEmissiveColor() const { return m_emissive; }
    const VectorArgb &getSpecularColor() const { return m_specular; }
    float getSpecularPower() const { return m_specularPower; }
    void setAmbientColor(const VectorArgb &c) { m_ambient = c; }
    void setDiffuseColor(const VectorArgb &c) { m_diffuse = c; }
    void setEmissiveColor(const VectorArgb &c) { m_emissive = c; }
    void setSpecularColor(const VectorArgb &c) { m_specular = c; }
    void setSpecularPower(float p) { m_specularPower = p; }

    bool operator==(const Material &o) const;   // reconstruction helper (member-wise), not an original function

private:
    VectorArgb m_ambient;
    VectorArgb m_diffuse;
    VectorArgb m_emissive;
    VectorArgb m_specular;
    float      m_specularPower;
};

SWG_PORTABLE_LAYOUT(sizeof(VectorArgb) == 0x10, "VectorArgb is 4 floats");
SWG_ORIGINAL_LAYOUT(sizeof(Material) == 0x44, "Material layout is read by the plugin with rep movsd x 0x11");

#endif
