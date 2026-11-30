// Shader.cpp -- Shader and ShaderTemplate base class (see Shader.h).
#include "Shader.h"

#include "ShaderTemplateList.h"

namespace
{
    const std::string &emptyString() { static const std::string s; return s; }   // the static std::string
}

// =================================================================================================================================
ShaderTemplate::ShaderTemplate(const CrcString &name) : m_users(0), m_name(name) {}
ShaderTemplate::~ShaderTemplate() {}

void ShaderTemplate::fetch() const
{
    ShaderTemplateList::enterCriticalSection();
    ++m_users;
    ShaderTemplateList::leaveCriticalSection();
}

void ShaderTemplate::release() const
{
    ShaderTemplateList::enterCriticalSection();
    if (--m_users <= 0)
    {
        ShaderTemplateList::stopTracking(this);
        delete const_cast<ShaderTemplate *>(this);   // virtual deleting destructor (vtable slot 0)
    }
    ShaderTemplateList::leaveCriticalSection();
}

int ShaderTemplate::getCustomizationVariableCount() const { return 0; }
const std::string &ShaderTemplate::getCustomizationVariableName(int) const { return emptyString(); }
CustomizationVariable *ShaderTemplate::createCustomizationVariable(int) const { return nullptr; }
bool ShaderTemplate::containsPrecalculatedVertexLighting() const { return false; }

// =================================================================================================================================
Shader::Shader(const ShaderTemplate &shaderTemplate) : m_users(0), m_template(&shaderTemplate) { m_template->fetch(); }
Shader::Shader(const Shader &shader) : m_users(0), m_template(shader.m_template) { m_template->fetch(); }
Shader::~Shader() { m_template->release(); }

void Shader::release() const
{
    if (--m_users <= 0)
        delete this;
}

const char *Shader::getName() const { return m_template->getName().getString(); }

void Shader::setCustomizationData(CustomizationData *) {}
void Shader::addCustomizationVariables(CustomizationData &) const {}
float Shader::alter(float) const { return 3.3e38f; }       // AlterResult::cms_keepNoAlter (float)
