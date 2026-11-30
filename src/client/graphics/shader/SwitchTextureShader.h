// SwitchTextureShader.h -- SwitchTextureShaderTemplate (FORM SWTS: one base shader template + a switcher + N texture overrides) and
// SwitchTextureShader (flips the texture of the base shader between the N override shaders).
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SWITCHTEXTURESHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_SWITCHTEXTURESHADER_H

#include "Shader.h"

#include <vector>

class Iff;
class Switcher;
class SwitcherTemplate;

class SwitchTextureShaderTemplate : public ShaderTemplate
{
    friend class SwitchTextureShader;
public:
    typedef std::vector<const Shader *> Shaders;

    static void install();
    static void remove();
    static ShaderTemplate *create(const CrcString &name, Iff &iff);

    virtual bool          isOpaqueSolid() const;
    virtual bool          isCollidable() const;
    virtual bool          castsShadows() const;
    virtual const Shader *fetchShader() const;
    virtual Shader       *fetchModifiableShader() const;
    const Shaders        *getShaders() const { return m_shaders; }

    SwitchTextureShaderTemplate(const CrcString &name, Iff &iff);
    virtual ~SwitchTextureShaderTemplate();

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    SwitchTextureShaderTemplate(const SwitchTextureShaderTemplate &);
    SwitchTextureShaderTemplate &operator=(const SwitchTextureShaderTemplate &);

    SwitcherTemplate     *m_switcherTemplate;     // +0x18
    const ShaderTemplate *m_shaderTemplate;       // +0x1c
    Shaders *const        m_shaders;              // +0x20
};

class SwitchTextureShader : public Shader
{
    friend class SwitchTextureShaderTemplate;
public:
    virtual Shader              *convertToModifiableShader() const;
    virtual bool                 obeysCustomizationData() const;
    virtual float                alter(float time) const;
    virtual const StaticShader  &prepareToView() const;
    virtual bool                 usesVertexShader() const;
    virtual const StaticShader  *getStaticShader() const;
    virtual StaticShader        *getStaticShader();
    const SwitchTextureShaderTemplate &getSwitchTextureShaderTemplate() const { return static_cast<const SwitchTextureShaderTemplate &>(getShaderTemplate()); }
    const Shader *getChildShader(int index) const { return (*m_shaders)[static_cast<size_t>(index)]; }   // test support
    int getCurrentState() const;      // test support

    explicit SwitchTextureShader(const SwitchTextureShaderTemplate &shaderTemplate);
protected:
    virtual ~SwitchTextureShader();
private:
    SwitchTextureShader();
    SwitchTextureShader(const SwitchTextureShader &);
    SwitchTextureShader &operator=(const SwitchTextureShader &);

    Switcher *const                  m_switcher;   // +0x0c
    const std::vector<const Shader *> *const m_shaders;   // +0x10
};

#endif
