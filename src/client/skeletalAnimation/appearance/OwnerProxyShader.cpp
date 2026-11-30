// OwnerProxyShader.cpp -- see OwnerProxyShader.h.
#include "OwnerProxyShader.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ShaderTemplateList.h"
#include "SkeletalAnimationCommon.h"
#include "StaticShader.h"
#include "Tag.h"

#include <cstring>

namespace
{
    const Tag TAG_OPST = TAG(O, P, S, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);

    // template statics: installed, no render shader, pool (0x1c)
    bool s_templateInstalled = false;
    Shader *s_noRenderShader = nullptr;
    MemoryBlockManager *s_templateManager = nullptr;
    // shader statics: enabled, no render shader, installed, stitchedSkinInheritsFromSelf, pool (0x10)
    bool s_shaderInstalled = false;
    bool s_enabled = false;
    bool s_stitchedSkinInheritsFromSelf = false;
    Shader *s_shaderNoRenderShader = nullptr;
    MemoryBlockManager *s_shaderManager = nullptr;

    const char *const cs_noRenderShaderTemplateName = "shader/owner_proxy_norender.sht";
    const char *const cs_sharedOwnerDirectoryName = "/shared_owner/";
    const char *const cs_shaderTemplateDirectory = "shader/";
    const char *const cs_shaderTemplateExtension = ".sht";
}

// ======================================================================================================================
// OwnerProxyShaderTemplate
// ======================================================================================================================

void *OwnerProxyShaderTemplate::operator new(size_t size)
{
    if (s_templateManager)
        return s_templateManager->allocate(false);
    return ::operator new(size);
}

void OwnerProxyShaderTemplate::operator delete(void *data)
{
    if (!data)
        return;
    if (s_templateManager)
        s_templateManager->free(data);
    else
        ::operator delete(data);
}

void OwnerProxyShaderTemplate::install()
{
    s_templateManager = new MemoryBlockManager("OwnerProxyShaderTemplate", true, memoryBlockElementSize<OwnerProxyShaderTemplate>(0x1c), 0, 0, 0);
#if !defined(_DEBUG)
    SWG_ORIGINAL_LAYOUT(sizeof(OwnerProxyShaderTemplate) <= 0x1c, "pool element 0x1c holds an OwnerProxyShaderTemplate");
#endif
    ShaderTemplateList::registerShaderTemplateType(TAG_OPST, OwnerProxyShaderTemplate::create);
    s_noRenderShader = ShaderTemplateList::fetchModifiableShader(ConstCharCrcString(cs_noRenderShaderTemplateName));
    s_templateInstalled = true;
    ExitChain::add(OwnerProxyShaderTemplate::remove, "OwnerProxyShaderTemplate");
}

void OwnerProxyShaderTemplate::remove()
{
    if (!s_templateInstalled)
        return;
    s_templateInstalled = false;
    ShaderTemplateList::deregisterShaderTemplateType(TAG_OPST);
    if (s_noRenderShader)
    {
        s_noRenderShader->release();
        s_noRenderShader = nullptr;
    }
    delete s_templateManager;
    s_templateManager = nullptr;
}

bool OwnerProxyShaderTemplate::isInstalled() { return s_templateInstalled; }

Shader &OwnerProxyShaderTemplate::fetchNoRenderShader()
{
    s_noRenderShader->fetch();
    return *s_noRenderShader;
}

ShaderTemplate *OwnerProxyShaderTemplate::create(const CrcString &name, Iff &iff)
{
    return new OwnerProxyShaderTemplate(name, iff);
}

OwnerProxyShaderTemplate::OwnerProxyShaderTemplate(const CrcString &name, Iff &iff) : ShaderTemplate(name), m_baseShaderTemplateName(nullptr)
{
    SkelIff::enterForm(iff, TAG_OPST);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        load_0000(iff);
    }
    else
    {
        std::string text = tagToString(version);
        for (char &c : text)
            if (c < 0x20 || c > 0x7e)
                c = '?';
        throw SkeletalAnimationError("unsupported OwnerProxyShaderTemplate version [" + text + "].");
    }
    iff.exitForm();
}

OwnerProxyShaderTemplate::~OwnerProxyShaderTemplate() { delete m_baseShaderTemplateName; }

void OwnerProxyShaderTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    const std::string name = iff.read_string();
    if (!m_baseShaderTemplateName)
        m_baseShaderTemplateName = new std::string(name);
    else
        *m_baseShaderTemplateName = name;
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
}

bool OwnerProxyShaderTemplate::isOpaqueSolid() const { return true; }
bool OwnerProxyShaderTemplate::isCollidable() const { return true; }
bool OwnerProxyShaderTemplate::castsShadows() const { return true; }

const Shader *OwnerProxyShaderTemplate::fetchShader() const
{
    Shader *const shader = new OwnerProxyShader(*this);
    shader->fetch();
    return shader;
}

Shader *OwnerProxyShaderTemplate::fetchModifiableShader() const
{
    Shader *const shader = new OwnerProxyShader(*this);
    shader->fetch();
    return shader;
}

// ======================================================================================================================
// OwnerProxyShader
// ======================================================================================================================

void *OwnerProxyShader::operator new(size_t size)
{
    if (s_shaderManager)
        return s_shaderManager->allocate(false);
    return ::operator new(size);
}

void OwnerProxyShader::operator delete(void *data)
{
    if (!data)
        return;
    if (s_shaderManager)
        s_shaderManager->free(data);
    else
        ::operator delete(data);
}

void OwnerProxyShader::install(bool stitchedSkinInheritsFromSelf)
{
    s_shaderManager = new MemoryBlockManager("OwnerProxyShader memoryBlockManager", true, memoryBlockElementSize<OwnerProxyShader>(0x10), 0, 0, 0);
#if !defined(_DEBUG)
    SWG_ORIGINAL_LAYOUT(sizeof(OwnerProxyShader) <= 0x10, "pool element 0x10 holds an OwnerProxyShader");
#endif
    s_shaderNoRenderShader = &OwnerProxyShaderTemplate::fetchNoRenderShader();
    s_enabled = true;
    s_shaderInstalled = true;
    s_stitchedSkinInheritsFromSelf = stitchedSkinInheritsFromSelf;
    ExitChain::add(OwnerProxyShader::remove, "OwnerProxyShader");
}

void OwnerProxyShader::remove()
{
    if (!s_shaderInstalled)
        return;
    s_shaderInstalled = false;
    if (s_shaderNoRenderShader)
    {
        s_shaderNoRenderShader->release();
        s_shaderNoRenderShader = nullptr;
    }
    delete s_shaderManager;
    s_shaderManager = nullptr;
}

bool OwnerProxyShader::isInstalled() { return s_shaderInstalled; }
void OwnerProxyShader::setEnabled(bool enabled) { s_enabled = enabled; }
bool OwnerProxyShader::isEnabled() { return s_enabled; }

OwnerProxyShader::OwnerProxyShader(const OwnerProxyShaderTemplate &shaderTemplate) : Shader(shaderTemplate), m_shader(&OwnerProxyShaderTemplate::fetchNoRenderShader())
{
}

OwnerProxyShader::~OwnerProxyShader()
{
    if (m_shader)
    {
        m_shader->release();
        m_shader = nullptr;
    }
}

Shader *OwnerProxyShader::convertToModifiableShader() const { return const_cast<OwnerProxyShader *>(this); }
bool OwnerProxyShader::obeysCustomizationData() const { return true; }
void OwnerProxyShader::setCustomizationData(CustomizationData *customizationData) { assignShader(customizationData); }
void OwnerProxyShader::addCustomizationVariables(CustomizationData &customizationData) const { m_shader->addCustomizationVariables(customizationData); }

const StaticShader &OwnerProxyShader::prepareToView() const
{
    if (s_enabled)
        return m_shader->prepareToView();
    return s_shaderNoRenderShader->prepareToView();
}

bool OwnerProxyShader::usesVertexShader() const { return m_shader->usesVertexShader(); }

// both jump through slot 7 (the const flavour) of the real shader
const StaticShader *OwnerProxyShader::getStaticShader() const { return static_cast<const Shader *>(m_shader)->getStaticShader(); }
StaticShader *OwnerProxyShader::getStaticShader() { return const_cast<StaticShader *>(static_cast<const Shader *>(m_shader)->getStaticShader()); }

const OwnerProxyShaderTemplate &OwnerProxyShader::getProxyShaderTemplate() const
{
    return static_cast<const OwnerProxyShaderTemplate &>(getShaderTemplate());
}

std::string OwnerProxyShader::buildOwnerShaderTemplateName(const std::string &appearanceTemplateName) const
{
    std::string prefixName;

    // strip any path from the appearance template name
    const std::string::size_type endOfDirectoryPos = appearanceTemplateName.find_last_of("/\\");
    if (endOfDirectoryPos != std::string::npos && (endOfDirectoryPos + 1) < appearanceTemplateName.length())
        prefixName.assign(appearanceTemplateName.begin() + static_cast<std::string::difference_type>(endOfDirectoryPos + 1), appearanceTemplateName.end());

    // truncate the extension
    const std::string::size_type extensionPos = prefixName.rfind('.');
    if (extensionPos != std::string::npos)
        prefixName.resize(extensionPos);

    prefixName += '_';

    return std::string(cs_shaderTemplateDirectory) + prefixName + getProxyShaderTemplate().getBaseShaderTemplateName() + cs_shaderTemplateExtension;
}

void OwnerProxyShader::assignShader(CustomizationData *customizationData)
{
    Shader *const oldShader = m_shader;

    if (!customizationData)
    {
        m_shader = &OwnerProxyShaderTemplate::fetchNoRenderShader();
    }
    else
    {
        const CustomizationData *const ownerCd = customizationData->getDirectoryOwner(cs_sharedOwnerDirectoryName);
        if (!ownerCd || (!s_stitchedSkinInheritsFromSelf && ownerCd == customizationData))
        {
            m_shader = &OwnerProxyShaderTemplate::fetchNoRenderShader();
        }
        else
        {
            const Object &ownerObject = ownerCd->getOwnerObject();
            const Appearance *const appearance = ownerObject.getAppearance();
            const AppearanceTemplate *const appearanceTemplate = appearance ? appearance->getAppearanceTemplate() : nullptr;
            const char *const atName = appearanceTemplate ? appearanceTemplate->getName() : nullptr;
            if (!atName || !std::strlen(atName))
            {
                m_shader = &OwnerProxyShaderTemplate::fetchNoRenderShader();
            }
            else
            {
                const std::string ownerShaderTemplateName = buildOwnerShaderTemplateName(atName);
                m_shader = ShaderTemplateList::fetchModifiableShader(TemporaryCrcString(ownerShaderTemplateName.c_str(), true));
                if (m_shader)
                {
                    if (dynamic_cast<const OwnerProxyShader *>(m_shader))
                    {
                        // the new shader points to an owner proxy shader: a cyclical dependency
                        m_shader->release();
                        m_shader = &OwnerProxyShaderTemplate::fetchNoRenderShader();
                    }
                    else
                    {
                        m_shader->setCustomizationData(customizationData);
                    }
                }
            }
        }
    }

    if (oldShader)
        oldShader->release();
}
