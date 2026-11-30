// BlueprintTextureRenderer.cpp -- the implementation of BlueprintTextureRenderer (see BlueprintTextureRenderer.h).
#include "BlueprintTextureRenderer.h"

#include "BlueprintSharedTextureRenderer.h"
#include "BlueprintTextureRendererTemplate.h"
#include "ConfigClientTextureRenderer.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "RangedIntCustomizationVariable.h"
#include "Fatal.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

namespace
{
    const std::string s_privatePrefix("/private/");
    const std::string s_sharedPrefix("/shared_owner/");

    // the loops of build the customization path of template variable `index` the same way: the private / shared prefix
    // (vtable slot 5 of the template) followed by the variable's short name (slot 4)
    std::string variablePath(BlueprintTextureRendererTemplate const &owner, int index)
    {
        std::string const &shortName = owner.getCustomizationVariableName(index);
        std::string path(owner.isCustomizationVariablePrivate(index) ? s_privatePrefix : s_sharedPrefix);
        path += shortName;
        return path;
    }

    // releases a held shared renderer, then clears the slot
    void dropShared(BlueprintSharedTextureRenderer const *&held)
    {
        if (held == nullptr)
            return;
        held->release();
        held = nullptr;
    }

    // the texture a fetch hands out is a counted reference; the readiness checks only need it alive for the call
    void discardTexture(Texture const *texture)
    {
        if (texture != nullptr)
            texture->release();
    }
}

std::string const &BlueprintTextureRenderer::getPrivateVariableNamePrefix() { return s_privatePrefix; }
std::string const &BlueprintTextureRenderer::getSharedVariableNamePrefix() { return s_sharedPrefix; }

BlueprintTextureRendererTemplate const &BlueprintTextureRenderer::getBlueprintTextureRendererTemplate() const
{
    return static_cast<BlueprintTextureRendererTemplate const &>(getTextureRendererTemplate());
}

// 0xc no customization data; +0x10 a heap vector with one zero per template variable (template slot 3 gives the count); +0x14 set so the
// first fetch bakes; +0x18 / +0x1c no shared renderers yet
BlueprintTextureRenderer::BlueprintTextureRenderer(BlueprintTextureRendererTemplate const &owner)
    : TextureRenderer(owner),
      m_customizationData(nullptr),
      m_intValues(new IntVector(static_cast<size_t>(owner.getCustomizationVariableCount()))),
      m_isModified(true),
      m_sharedTextureRenderer(nullptr),
      m_previousSharedTextureRenderer(nullptr)
{
}

// the deleting form is: previous (+0x1c) first, then current (+0x18), the value vector, and last the listener registration
BlueprintTextureRenderer::~BlueprintTextureRenderer()
{
    dropShared(m_previousSharedTextureRenderer);
    dropShared(m_sharedTextureRenderer);
    delete m_intValues;

    CustomizationData *const data = m_customizationData;
    if (data == nullptr)
        return;
    data->deregisterModificationListener(&BlueprintTextureRenderer::handleCustomizationModificationCallback, this);
    data->release();
    m_customizationData = nullptr;
}

// The original returns true unconditionally: the "unexpected call" warning of this slot is compiled out of the release build
bool BlueprintTextureRenderer::render()
{
    return true;
}

void BlueprintTextureRenderer::setCustomizationData(CustomizationData *data)
{
    // only a renderer that has variables (a non-empty +0x10 vector) follows customization data, and a repeated pointer changes nothing
    bool const hasVariables = (m_intValues != nullptr) && !m_intValues->empty();
    if (!hasVariables || data == m_customizationData)
        return;

    if (CustomizationData *const old = m_customizationData)
    {
        old->deregisterModificationListener(&BlueprintTextureRenderer::handleCustomizationModificationCallback, this);
        old->release();
    }

    m_customizationData = data;
    if (data == nullptr)
        return;

    data->registerModificationListener(&BlueprintTextureRenderer::handleCustomizationModificationCallback, this);
    handleCustomizationModification(*data);
    data->fetch();                                                                                                  // ++reference count
}

// every template variable missing from `data` is added under its full path, created by template slot 6
void BlueprintTextureRenderer::addCustomizationVariables(CustomizationData &data) const
{
    BlueprintTextureRendererTemplate const &owner = getBlueprintTextureRendererTemplate();
    int const count = owner.getCustomizationVariableCount();
    for (int index = 0; index < count; ++index)
    {
        std::string const path = variablePath(owner, index);
        if (data.findConstVariable(path) == nullptr)
            data.addVariableTakeOwnership(path, owner.createCustomizationVariable(index));
    }
}

Texture const *BlueprintTextureRenderer::fetchTexture() const
{
    if (ConfigClientTextureRenderer::getDisableTextureBaking())
        return TextureList::fetchDefaultTexture();

    if (!m_isModified)
    {
        BlueprintSharedTextureRenderer const *const current = m_sharedTextureRenderer;
        // deviation: retail reads +0x18 of a null current renderer and crashes
        if (current == nullptr)
            Fatal("BlueprintTextureRenderer::fetchTexture: no shared texture renderer");

        // while the current bake is unfinished the previous texture stays on screen
        if (!current->isBakingComplete() && m_previousSharedTextureRenderer != nullptr)
            return m_previousSharedTextureRenderer->fetchTexture();

        Texture const *const shown = current->fetchTexture();
        dropShared(m_previousSharedTextureRenderer);
        return shown;
    }

    // the values changed (or this is the first fetch): look up the shared renderer for the present values
    m_isModified = false;
    BlueprintSharedTextureRenderer const *const fresh = getBlueprintTextureRendererTemplate().fetchSharedTextureRenderer(*m_intValues);

    Texture const *shown = nullptr;
    if (fresh->isBakingComplete())
    {
        shown = fresh->fetchTexture();
        dropShared(m_previousSharedTextureRenderer);
        dropShared(m_sharedTextureRenderer);
    }
    else if (m_sharedTextureRenderer == nullptr)
    {
        // nothing older to fall back on: hand out the texture that is still baking
        shown = fresh->fetchTexture();
    }
    else if (!m_sharedTextureRenderer->isBakingComplete() && m_previousSharedTextureRenderer != nullptr)
    {
        // the current renderer never finished: the older previous one keeps showing, the unfinished one goes
        shown = m_previousSharedTextureRenderer->fetchTexture();
        dropShared(m_sharedTextureRenderer);
    }
    else
    {
        // the current renderer is demoted to previous and shown until the fresh one is baked
        dropShared(m_previousSharedTextureRenderer);
        m_previousSharedTextureRenderer = m_sharedTextureRenderer;
        m_sharedTextureRenderer = nullptr;
        shown = m_previousSharedTextureRenderer->fetchTexture();
    }

    m_sharedTextureRenderer = fresh;
    return shown;
}

// a fetch first (it may start a bake), then the readiness of the current shared renderer (its slot 4)
bool BlueprintTextureRenderer::isTextureReady() const
{
    if (ConfigClientTextureRenderer::getDisableTextureBaking())
        return true;

    Texture const *const texture = fetchTexture();
    bool ready = false;
    if (m_sharedTextureRenderer != nullptr)
        ready = m_sharedTextureRenderer->isTextureReady();
    discardTexture(texture);
    return ready;
}

// the cdecl listener; the context is the renderer that registered it
void BlueprintTextureRenderer::handleCustomizationModificationCallback(CustomizationData const &data, void const *context)
{
    auto *const self = static_cast<BlueprintTextureRenderer *>(const_cast<void *>(context));
    self->handleCustomizationModification(data);
}

// copy every variable's value (slot 7 of the ranged int variable) into the +0x10 vector; any change marks the renderer modified and bakes at once
// (so the new texture is ready by the next render pass)
void BlueprintTextureRenderer::handleCustomizationModification(CustomizationData const &)
{
    BlueprintTextureRendererTemplate const &owner = getBlueprintTextureRendererTemplate();
    IntVector &values = *m_intValues;
    int const count = owner.getCustomizationVariableCount();

    int changes = 0;
    for (int index = 0; index < count; ++index)
    {
        std::string const path = variablePath(owner, index);
        CustomizationVariable const *const found = m_customizationData->findConstVariable(path);
        if (found == nullptr)
        {
            if (ConfigClientGraphics::getLogBadCustomizationData())
                Warning("BlueprintTextureRenderer [%s]: no customization data variable for variable [%s].", owner.getCrcName().getString(), path.c_str());
            continue;
        }

        int const latest = static_cast<RangedIntCustomizationVariable const *>(found)->getValue();
        int &slot = values[static_cast<size_t>(index)];
        if (slot == latest)
            continue;
        slot = latest;
        ++changes;
    }

    if (changes == 0)
        return;
    m_isModified = true;
    discardTexture(fetchTexture());
}
