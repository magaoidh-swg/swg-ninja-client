// CustomizableShader.h -- the per-use instance of a CustomizableShaderTemplate: a modifiable copy of the base shader whose materials / textures / texture
// factors are rewritten from the customization variables whenever they change.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_CUSTOMIZABLE_CUSTOMIZABLESHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_CUSTOMIZABLE_CUSTOMIZABLESHADER_H

#include "Colors.h"
#include "Shader.h"

#include <string>
#include <vector>

class CustomizableShaderTemplate;
class CustomizationData;

class CustomizableShader : public Shader
{
    friend class CustomizableShaderTemplate;

public:
    typedef std::vector<PackedArgb>         PackedArgbVector;
    typedef std::vector<const std::string*> StringVector;

    virtual Shader             *convertToModifiableShader() const;
    virtual bool                obeysCustomizationData() const;
    virtual void                setCustomizationData(CustomizationData *customizationData);
    virtual void                addCustomizationVariables(CustomizationData &customizationData) const;
    virtual float               alter(float time) const;
    virtual const StaticShader &prepareToView() const;
    virtual bool                usesVertexShader() const;
    virtual const StaticShader *getStaticShader() const;
    virtual StaticShader       *getStaticShader();

    bool                        getHueInfo(StringVector &variableNames, PackedArgbVector &colors) const;

    // reconstruction helpers (tests)
    Shader                     *getBaseShader() { return m_baseShader; }
    const std::vector<int>     &getIntValues() const { return m_intValues; }
    bool                        isModified() const { return m_isModified; }
    const CustomizationData    *getCustomizationData() const { return m_customizationData; }

    static const std::string    cms_privateVariablePathPrefix;       // "/private/"
    static const std::string    cms_sharedVariablePathPrefix;        // "/shared_owner/"

private:
    static void handleCustomizationModificationCallback(const CustomizationData &customizationData, const void *context);

    explicit CustomizableShader(const CustomizableShaderTemplate &customizableShaderTemplate);
    virtual ~CustomizableShader();

    const CustomizableShaderTemplate &getCustomizableShaderTemplate() const;
    void handleCustomizationModification(const CustomizationData &customizationData);

    CustomizableShader();
    CustomizableShader(const CustomizableShader &);
    CustomizableShader &operator=(const CustomizableShader &);

    Shader            *const m_baseShader;            // +0xc
    CustomizationData       *m_customizationData;     // +0x10
    std::vector<int>         m_intValues;             // +0x14 (a heap std::vector in the original)
    mutable bool             m_isModified;            // +0x18
};

#endif
