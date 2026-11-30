// Shader.h -- abstract per-use shader instance and ShaderTemplate -- the shared description it was made from.
//
//
//   ShaderTemplate  object 0x18: +0 vptr, +4 int users, +8 PersistentCrcString m_name
//     slots: 0 destructor  1 getCustomizationVariableCount  2 getCustomizationVariableName
//     3 createCustomizationVariable  4 isOpaqueSolid  5 isCollidable  6 castsShadows (pure)  7 containsPrecalculatedVertexLighting
//  8 fetchShader  9 fetchModifiableShader (pure)
//   ShaderTemplate(const CrcString &) ~ShaderTemplate fetch release
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADER_H

#include "CrcStrings.h"

#include <cstddef>
#include <string>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

class CustomizationData;        // sharedObject / customization -- only used by reference here
class CustomizationVariable;
class Shader;
class StaticShader;

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderTemplate
{
    friend class ShaderTemplateList;
public:
    explicit ShaderTemplate(const CrcString &name);
    virtual ~ShaderTemplate();

    void fetch() const;
    void release() const;
    const CrcString &getName() const { return m_name; }

    virtual int                     getCustomizationVariableCount() const;
    virtual const std::string      &getCustomizationVariableName(int index) const;
    virtual CustomizationVariable  *createCustomizationVariable(int index) const;
    virtual bool                    isOpaqueSolid() const = 0;
    virtual bool                    isCollidable() const = 0;
    virtual bool                    castsShadows() const = 0;
    virtual bool                    containsPrecalculatedVertexLighting() const;
    virtual const Shader           *fetchShader() const = 0;
    virtual Shader                 *fetchModifiableShader() const = 0;

    int getUsers() const { return m_users; }                            // test support

private:
    ShaderTemplate();
    ShaderTemplate(const ShaderTemplate &);
    ShaderTemplate &operator=(const ShaderTemplate &);

    mutable int          m_users;      // +0x04
    PersistentCrcString  m_name;       // +0x08
};

SWG_ORIGINAL_LAYOUT(sizeof(ShaderTemplate) == 0x18, "ShaderTemplate is 0x18 bytes");

// ---------------------------------------------------------------------------------------------------------------------------------
class Shader
{
public:
    void fetch() const { ++m_users; }
    void release() const;
    const ShaderTemplate &getShaderTemplate() const { return *m_template; }
    const char *getName() const;                                        // DllExport ?getName@Shader@@QBEPBDXZ

    virtual Shader               *convertToModifiableShader() const = 0;            // slot 0
    virtual bool                  obeysCustomizationData() const = 0;               // slot 1
    virtual void                  setCustomizationData(CustomizationData *customizationData);        // slot 2 (no-op)
    virtual void                  addCustomizationVariables(CustomizationData &customizationData) const;   // slot 3 (no-op)
    virtual float                 alter(float time) const;
    virtual const StaticShader   &prepareToView() const = 0;                        // slot 5
    virtual bool                  usesVertexShader() const = 0;                     // slot 6
    virtual const StaticShader   *getStaticShader() const = 0;                      // slot 7
    virtual StaticShader         *getStaticShader() = 0;                            // slot 8

    int getUsers() const { return m_users; }                            // test support

protected:
    Shader(const Shader &shader);
    explicit Shader(const ShaderTemplate &shaderTemplate);
    virtual ~Shader();

private:
    Shader();
    Shader &operator=(const Shader &);

    mutable int           m_users;      // +0x04
    const ShaderTemplate *m_template;   // +0x08

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(Shader, m_template) == EngineObjectLayout::Shader::shaderTemplate, "Shader: the template the plugin reads");
    }
};

#endif
