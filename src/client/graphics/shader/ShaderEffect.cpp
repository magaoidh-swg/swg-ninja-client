// ShaderEffect.cpp -- see ShaderEffect.h.
#include "ShaderEffect.h"

#include "Iff.h"
#include "ShaderEffectList.h"
#include "ShaderHost.h"
#include "ShaderImplementation.h"
#include "ShaderImplementationList.h"

namespace
{
    const Tag TAG_EFCT = TAG_STR("EFCT");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
}

ShaderEffect::ShaderEffect(const CrcString &fileName, Iff &iff)
    : m_users(0), m_name(fileName), m_implementation(nullptr), m_containsPrecalculatedVertexLighting(false)
{
    load(iff);
}

ShaderEffect::~ShaderEffect()
{
    if (m_implementation)
    {
        m_implementation->release();
        m_implementation = nullptr;
    }
}

void ShaderEffect::fetch() const
{
    ShaderEffectList::enterCriticalSection();
    ++m_users;
    ShaderEffectList::leaveCriticalSection();
}

void ShaderEffect::release() const
{
    ShaderEffectList::enterCriticalSection();
    if (--m_users <= 0)
    {
        ShaderEffectList::remove(this);
        delete this;
    }
    ShaderEffectList::leaveCriticalSection();
}

void ShaderEffect::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_EFCT, "ShaderEffect::load");
    const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();      // unknown version: skipped silently (only formats a location string)
}

// Takes the first supported implementation; when ConfigClientGraphics::getLoadAllAssetsRegardlessOfShaderCapability is set the remaining
// ones are loaded (to validate them / pre-load their programs) and immediately released again.
void ShaderEffect::loadImplementations(Iff &iff, int numberOfImplementations)
{
    int i = 0;
    for (; !m_implementation && i < numberOfImplementations; ++i)
        m_implementation = ShaderImplementationList::fetch(iff);
    if (ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability)
    {
        for (; i < numberOfImplementations; ++i)
        {
            const ShaderImplementation *imp = ShaderImplementationList::fetch(iff);
            if (imp)
                imp->release();
        }
    }
}

void ShaderEffect::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "ShaderEffect::load_0000");
    ShaderHost::requireChunk(iff, TAG_DATA, "ShaderEffect::load_0000");
    const int numberOfImplementations = iff.read_int8();
    iff.exitChunk();
    loadImplementations(iff, numberOfImplementations);
    iff.exitForm();
}

void ShaderEffect::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "ShaderEffect::load_0001");
    ShaderHost::requireChunk(iff, TAG_DATA, "ShaderEffect::load_0001");
    const int numberOfImplementations = iff.read_int8();
    m_containsPrecalculatedVertexLighting = iff.read_uint8() != 0;
    iff.exitChunk();
    loadImplementations(iff, numberOfImplementations);
    iff.exitForm();
}
