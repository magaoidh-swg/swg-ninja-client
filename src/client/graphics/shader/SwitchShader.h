// SwitchShader.h -- SwitchShaderTemplate (FORM SWSH: a switcher + N child shader templates) and SwitchShader (picks one child per frame).
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SWITCHSHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_SWITCHSHADER_H

#include "Shader.h"

#include <vector>

class Iff;
class Switcher;
class SwitcherTemplate;

class SwitchShaderTemplate : public ShaderTemplate
{
    friend class SwitchShader;
public:
    typedef std::vector<const ShaderTemplate *> ShaderTemplates;

    static void install();
    static void remove();
    static ShaderTemplate *create(const CrcString &name, Iff &iff);

    virtual bool          isOpaqueSolid() const;
    virtual bool          isCollidable() const;
    virtual bool          castsShadows() const;
    virtual const Shader *fetchShader() const;
    virtual Shader       *fetchModifiableShader() const;
    const ShaderTemplates *getShaderTemplates() const { return m_shaderTemplate; }

    SwitchShaderTemplate(const CrcString &name, Iff &iff);
    virtual ~SwitchShaderTemplate();

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    SwitchShaderTemplate(const SwitchShaderTemplate &);
    SwitchShaderTemplate &operator=(const SwitchShaderTemplate &);

    SwitcherTemplate *m_switcherTemplate;      // +0x18
    ShaderTemplates  *m_shaderTemplate;        // +0x1c
};

class SwitchShader : public Shader
{
    friend class SwitchShaderTemplate;
public:
    virtual Shader              *convertToModifiableShader() const;
    virtual bool                 obeysCustomizationData() const;
    virtual void                 setCustomizationData(CustomizationData *customizationData);
    virtual void                 addCustomizationVariables(CustomizationData &customizationData) const;
    virtual float                alter(float time) const;
    virtual const StaticShader  &prepareToView() const;
    virtual bool                 usesVertexShader() const;
    virtual const StaticShader  *getStaticShader() const;
    virtual StaticShader        *getStaticShader();
    const SwitchShaderTemplate  &getSwitchShaderTemplate() const { return static_cast<const SwitchShaderTemplate &>(getShaderTemplate()); }
    int getNumberOfChildren() const { return static_cast<int>(m_shader->size()); }
    int getCurrentState() const;      // test support: Switcher::getState on the live switcher (advances DeltaFrameSwitcher like the original)
    const Shader *getChildShader(int index) const { return (*m_shader)[static_cast<size_t>(index)]; }   // test support

    explicit SwitchShader(const SwitchShaderTemplate &shaderTemplate);
protected:
    virtual ~SwitchShader();
private:
    SwitchShader();
    SwitchShader(const SwitchShader &);
    SwitchShader &operator=(const SwitchShader &);

    typedef std::vector<const Shader *> Shaders;
    Switcher *m_switcher;      // +0x0c
    Shaders  *m_shader;        // +0x10
};

#endif
