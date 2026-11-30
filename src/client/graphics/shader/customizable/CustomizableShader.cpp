// CustomizableShader.cpp -- see CustomizableShader.h.
#include "CustomizableShader.h"

#include "CrcStrings.h"
#include "CustomizableShaderTemplate.h"
#include "CustomizationData.h"
#include "Fatal.h"
#include "RangedIntCustomizationVariable.h"
#include "StaticShader.h"
#include "clientGraphics/ConfigClientGraphics.h"

const std::string CustomizableShader::cms_privateVariablePathPrefix("/private/");
const std::string CustomizableShader::cms_sharedVariablePathPrefix("/shared_owner/");

inline const CustomizableShaderTemplate &CustomizableShader::getCustomizableShaderTemplate() const
{
    return *static_cast<const CustomizableShaderTemplate *>(&getShaderTemplate());
}

Shader *CustomizableShader::convertToModifiableShader() const { return const_cast<CustomizableShader *>(this); }     // mov eax, ecx
bool CustomizableShader::obeysCustomizationData() const { return true; }

void CustomizableShader::setCustomizationData(CustomizationData *customizationData)
{
    //-- a shader that no customization variable influences ignores the call
    if (m_intValues.empty())
        return;

    //-- same instance again
    if (customizationData == m_customizationData)
        return;

    //-- drop the old CustomizationData (its modification callback and our reference)
    if (m_customizationData)
    {
        m_customizationData->deregisterModificationListener(handleCustomizationModificationCallback, this);
        m_customizationData->release();
    }

    m_customizationData = customizationData;

    if (m_customizationData)
    {
        m_customizationData->registerModificationListener(handleCustomizationModificationCallback, this);

        //-- the new data may hold values different from ours
        handleCustomizationModification(*m_customizationData);

        m_customizationData->fetch();
    }
}

// create a CustomizationVariable for every template variable the CustomizationData does not have yet
void CustomizableShader::addCustomizationVariables(CustomizationData &customizationData) const
{
    const CustomizableShaderTemplate &shaderTemplate = getCustomizableShaderTemplate();
    const int variableCount = shaderTemplate.getCustomizationVariableCount();
    for (int i = 0; i < variableCount; ++i)
    {
        const std::string &templateVariableName = shaderTemplate.getCustomizationVariableName(i);
        const std::string fullVariableName = (shaderTemplate.isCustomizationVariablePrivate(i) ? cms_privateVariablePathPrefix : cms_sharedVariablePathPrefix) + templateVariableName;
        if (customizationData.findConstVariable(fullVariableName))
            continue;
        customizationData.addVariableTakeOwnership(fullVariableName, shaderTemplate.createCustomizationVariable(i));
    }
}

// alters the base shader and asks to be altered every frame (the retail return is the constant 0.0, AlterResult::cms_alterNextFrame)
float CustomizableShader::alter(float time) const
{
    m_baseShader->alter(time);
    return 0.0f;
}

const StaticShader &CustomizableShader::prepareToView() const
{
    const StaticShader &baseStaticShader = m_baseShader->prepareToView();
    if (m_isModified)
    {
        getCustomizableShaderTemplate().applyShaderSettings(m_intValues, const_cast<StaticShader &>(baseStaticShader));
        m_isModified = false;
    }
    return baseStaticShader;
}

bool CustomizableShader::usesVertexShader() const { return m_baseShader->usesVertexShader(); }

// both jump through slot 7 (+0x1c) of the base shader
const StaticShader *CustomizableShader::getStaticShader() const { return static_cast<const Shader *>(m_baseShader)->getStaticShader(); }
StaticShader *CustomizableShader::getStaticShader() { return const_cast<StaticShader *>(static_cast<const Shader *>(m_baseShader)->getStaticShader()); }

bool CustomizableShader::getHueInfo(StringVector &variableNames, PackedArgbVector &colors) const
{
    return getCustomizableShaderTemplate().getHueInfo(m_intValues, variableNames, colors);
}

void CustomizableShader::handleCustomizationModificationCallback(const CustomizationData &customizationData, const void *context)
{
    CustomizableShader *const shader = const_cast<CustomizableShader *>(static_cast<const CustomizableShader *>(context));
    shader->handleCustomizationModification(customizationData);
}

// users 0 (Shader base), base shader = template's base template->fetchModifiableShader, one zeroed int per variable, modified
CustomizableShader::CustomizableShader(const CustomizableShaderTemplate &customizableShaderTemplate)
    : Shader(customizableShaderTemplate), m_baseShader(customizableShaderTemplate.getBaseShaderTemplate().fetchModifiableShader()), m_customizationData(nullptr),
      m_intValues(static_cast<size_t>(customizableShaderTemplate.getCustomizationVariableCount()), 0), m_isModified(true)
{
}

CustomizableShader::~CustomizableShader()
{
    m_baseShader->release();
    if (m_customizationData)
    {
        m_customizationData->deregisterModificationListener(handleCustomizationModificationCallback, this);
        m_customizationData->release();
        m_customizationData = nullptr;
    }
}

void CustomizableShader::handleCustomizationModification(const CustomizationData &)
{
    const CustomizableShaderTemplate &shaderTemplate = getCustomizableShaderTemplate();
    bool modified = false;

    const int variableCount = shaderTemplate.getCustomizationVariableCount();
    for (int i = 0; i < variableCount; ++i)
    {
        const std::string &templateVariableName = shaderTemplate.getCustomizationVariableName(i);
        const std::string fullVariableName = (shaderTemplate.isCustomizationVariablePrivate(i) ? cms_privateVariablePathPrefix : cms_sharedVariablePathPrefix) + templateVariableName;

        const RangedIntCustomizationVariable *const variable = static_cast<const RangedIntCustomizationVariable *>(m_customizationData->findConstVariable(fullVariableName));
        if (!variable)
        {
            if (ConfigClientGraphics::getLogBadCustomizationData())
                Warning("CustomizableShader [%s]: no customization data variable for variable [%s].\n", shaderTemplate.getName().getString(), fullVariableName.c_str());
            continue;
        }

        const int newValue = variable->getValue();
        int &localVariable = m_intValues[static_cast<size_t>(i)];
        if (localVariable != newValue)
        {
            localVariable = newValue;
            modified = true;
        }
    }

    if (modified)
        m_isModified = true;
}
