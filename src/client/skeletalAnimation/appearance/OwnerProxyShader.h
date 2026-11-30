// OwnerProxyShader.h -- OwnerProxyShaderTemplate (FORM OPST: the base shader template name) and OwnerProxyShader: a shader that, for a wearable's skin, takes the shader of the
// OWNER (the creature wearing it) so the skin matches the creature's customised skin shader.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_OWNERPROXYSHADER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_OWNERPROXYSHADER_H

#include "Shader.h"

#include <string>

class Iff;

class OwnerProxyShaderTemplate : public ShaderTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static ShaderTemplate *create(const CrcString &name, Iff &iff);
    static Shader &fetchNoRenderShader();

    static void *operator new(size_t size);
    static void operator delete(void *data);

    virtual bool isOpaqueSolid() const;
    virtual bool isCollidable() const;
    virtual bool castsShadows() const;
    virtual const Shader *fetchShader() const;
    virtual Shader *fetchModifiableShader() const;

    const std::string &getBaseShaderTemplateName() const { return *m_baseShaderTemplateName; }

    OwnerProxyShaderTemplate(const CrcString &name, Iff &iff);
    virtual ~OwnerProxyShaderTemplate();

private:
    OwnerProxyShaderTemplate(const OwnerProxyShaderTemplate &);
    OwnerProxyShaderTemplate &operator=(const OwnerProxyShaderTemplate &);
    void load_0000(Iff &iff);

    std::string *m_baseShaderTemplateName;   // +0x18
};

class OwnerProxyShader : public Shader
{
public:
    static void install(bool stitchedSkinInheritsFromSelf = false);
    static void remove();
    static bool isInstalled();
    static void setEnabled(bool enabled);
    static bool isEnabled();

    static void *operator new(size_t size);
    static void operator delete(void *data);

    explicit OwnerProxyShader(const OwnerProxyShaderTemplate &shaderTemplate);

    virtual Shader *convertToModifiableShader() const;
    virtual bool obeysCustomizationData() const;
    virtual void setCustomizationData(CustomizationData *customizationData);
    virtual void addCustomizationVariables(CustomizationData &customizationData) const;
    virtual const StaticShader &prepareToView() const;
    virtual bool usesVertexShader() const;
    virtual const StaticShader *getStaticShader() const;
    virtual StaticShader *getStaticShader();

    const Shader *getRealShader() const { return m_shader; }

    // the name assignShader fetches for an owner whose appearance template is `appearanceTemplateName`
    std::string buildOwnerShaderTemplateName(const std::string &appearanceTemplateName) const;

protected:
    virtual ~OwnerProxyShader();

private:
    OwnerProxyShader();
    OwnerProxyShader(const OwnerProxyShader &);
    OwnerProxyShader &operator=(const OwnerProxyShader &);

    void assignShader(CustomizationData *customizationData);
    const OwnerProxyShaderTemplate &getProxyShaderTemplate() const;

    Shader *m_shader;   // +0xc
};

#endif
