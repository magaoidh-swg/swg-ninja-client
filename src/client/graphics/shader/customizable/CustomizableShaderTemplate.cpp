// CustomizableShaderTemplate.cpp -- see CustomizableShaderTemplate.h.
//
// Deviations from the retail code (each deliberate; lists them)
//   * An unsupported CSHD version, or an unknown material operation chunk, is a Fatal here.  The retail code carries on: the version switch simply loads
//     nothing (the base shader template stays NULL and the first isOpaqueSolid / fetchShader dereferences it), and createIntOperation returns NULL WITHOUT
//     consuming the chunk, so `while (!atEndOfForm())` pushes NULL operations until memory runs out.  No shipped CSHD hits either path.
//   * A variable index that does not name a palette factory (an operation referring to a ranged int variable of the same name, which the retail code would
//     read through the wrong class) is skipped with a Warning instead of reading garbage.
//   * EMCL: the retail dispatcher selects EmissiveMaterialIntOperation for an 'EMCL' chunk but that class's loaders enter a chunk named 'DFCL' (copy and
//     paste in the retail source).  Reproduced exactly: an EMCL chunk is a Fatal ("expected chunk DFCL") here, where retail would read garbage.  The install's
//     data has no EMCL chunk (see the census in tests/customizableShader).
//   * Defensive index checks the retail code does not have (it indexes the vectors unchecked; variable indices always come from submit*Variable and
//     m_intValues has one entry per variable, and no shipped CSHD selects a texture past its TXTR list): fetchTexture warns and returns NULL for an index outside the cached
//     texture vector; the texture / texture-factor / material operations skip, and getHueInfo reads 0, when the value vector is shorter than the
//     variable index.
#include "CustomizableShaderTemplate.h"

#include "CrcStrings.h"
#include "CustomizableShader.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "Material.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"

#include <algorithm>

namespace
{
    const Tag TAG_AMCL = TAG_STR("AMCL");
    const Tag TAG_CSHD = TAG_STR("CSHD");
    const Tag TAG_CUST = TAG_STR("CUST");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_DFCL = TAG_STR("DFCL");
    const Tag TAG_EMCL = TAG_STR("EMCL");
    const Tag TAG_ENTR = TAG_STR("ENTR");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_MATR = TAG_STR("MATR");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_PAL  = TAG_STR("PAL ");
    const Tag TAG_TFAC = TAG_STR("TFAC");
    const Tag TAG_TX1D = TAG_STR("TX1D");
    const Tag TAG_TXTR = TAG_STR("TXTR");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    std::string tagText(Tag tag)
    {
        char b[5] = { static_cast<char>(tag >> 24), static_cast<char>(tag >> 16), static_cast<char>(tag >> 8), static_cast<char>(tag), 0 };
        return b;
    }

    // `delete` of every pointer then of the vector (PointerDeleter + delete in the retail destructor)
    template <class T> void deleteAll(std::vector<T *> *v)
    {
        if (!v)
            return;
        for (typename std::vector<T *>::iterator i = v->begin(); i != v->end(); ++i)
            delete *i;
        delete v;
    }
}

bool                CustomizableShaderTemplate::ms_installed = false;
MemoryBlockManager *CustomizableShaderTemplate::ms_memoryBlockManager = nullptr;

// =================================================================================================================================
// IntVariableFactory family
// =================================================================================================================================
class CustomizableShaderTemplate::IntVariableFactory
{
public:
    virtual ~IntVariableFactory() {}                                                // deleting; compiler thunk
    virtual CustomizationVariable *createCustomizationVariable() const = 0;        // slot 1

    const std::string &getVariableName() const { return m_variableName; }            // +4
    bool               isVariablePrivate() const { return m_variableIsPrivate; }     // +0x10

protected:
    IntVariableFactory(const std::string &variableName, bool variableIsPrivate)
        : m_variableName(variableName), m_variableIsPrivate(variableIsPrivate) {}

private:
    IntVariableFactory(const IntVariableFactory &);
    IntVariableFactory &operator=(const IntVariableFactory &);

    const std::string m_variableName;
    const bool        m_variableIsPrivate;
};

class CustomizableShaderTemplate::PaletteColorVariableFactory : public CustomizableShaderTemplate::IntVariableFactory
{
public:
    PaletteColorVariableFactory(const std::string &variableName, bool variableIsPrivate, const CrcString &paletteArgbPathName, int defaultPaletteEntry)
        : IntVariableFactory(variableName, variableIsPrivate), m_palette(PaletteArgbList::fetch(paletteArgbPathName)), m_defaultPaletteEntryIndex(defaultPaletteEntry) {}
    virtual ~PaletteColorVariableFactory() { m_palette->release(); }

    virtual CustomizationVariable *createCustomizationVariable() const
    {
        return new PaletteColorCustomizationVariable(m_palette, m_defaultPaletteEntryIndex);
    }
    const PaletteArgb *fetchPalette() const                                           // reference count, return the palette
    {
        m_palette->fetch();
        return m_palette;
    }
    int getDefaultPaletteEntryIndex() const { return m_defaultPaletteEntryIndex; }
    const PaletteArgb *getPalette() const { return m_palette; }

private:
    const PaletteArgb *const m_palette;             // +0x14
    const int                m_defaultPaletteEntryIndex;   // +0x18
};

class CustomizableShaderTemplate::RangedIntVariableFactory : public CustomizableShaderTemplate::IntVariableFactory
{
public:
    RangedIntVariableFactory(const std::string &variableName, bool variableIsPrivate, int minValueInclusive, int defaultValue, int maxValueExclusive)
        : IntVariableFactory(variableName, variableIsPrivate), m_minValueInclusive(minValueInclusive), m_defaultValue(defaultValue), m_maxValueExclusive(maxValueExclusive)
    {
        if (m_maxValueExclusive < m_minValueInclusive)
            WarningStrictFatal("min value [%d] > max value [%d].", m_minValueInclusive, m_maxValueExclusive);
        if (m_defaultValue <= m_minValueInclusive - 1 || m_maxValueExclusive <= m_defaultValue)
            WarningStrictFatal("default [%d] out of valid range [%d..%d)", m_defaultValue, m_minValueInclusive, m_maxValueExclusive);
    }

    virtual CustomizationVariable *createCustomizationVariable() const                // BasicRangedIntCustomizationVariable(min, default, max)
    {
        return new BasicRangedIntCustomizationVariable(m_minValueInclusive, m_defaultValue, m_maxValueExclusive);
    }
    int getMinValueInclusive() const { return m_minValueInclusive; }
    int getDefaultValue() const { return m_defaultValue; }
    int getMaxValueExclusive() const { return m_maxValueExclusive; }

private:
    int m_minValueInclusive;     // +0x14
    int m_defaultValue;          // +0x18
    int m_maxValueExclusive;     // +0x1c
};

namespace
{
    // The retail operations index the factory vector with their variable index and use the entry as a PaletteColorVariableFactory without checking.
    template <class Factory, class Vector> const Factory *paletteFactoryAt(const Vector &factories, int index, const char *where)
    {
        if (index < 0 || static_cast<size_t>(index) >= factories.size())
        {
            Warning("%s: variable index %d out of range (%d variables)", where, index, static_cast<int>(factories.size()));
            return nullptr;
        }
        const Factory *const factory = dynamic_cast<const Factory *>(factories[static_cast<size_t>(index)]);
        if (!factory)
            Warning("%s: variable %d is not a palette colour variable", where, index);
        return factory;
    }
}

// =================================================================================================================================
// MaterialIntOperation family
// =================================================================================================================================
class CustomizableShaderTemplate::MaterialIntOperation
{
public:
    MaterialIntOperation() {}
    virtual ~MaterialIntOperation() {}                                               // deleting; compiler thunks
    virtual void execute(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, Material &material) const = 0;   // slot 1

    virtual char getKind() const = 0;                                                // helper (no original counterpart)
    int          getVariableIndex() const { return m_variableIndex; }

protected:
    // shared body of the ambient / diffuse / emissive executes: fetch the palette of the variable, look up the selected entry (silent clamp)
    // convert to VectorArgb, release the palette
    bool lookupColor(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, VectorArgb &color) const
    {
        typedef CustomizableShaderTemplate::PaletteColorVariableFactory Factory;
        const Factory *const factory = paletteFactoryAt<Factory>(intVariableFactoryVector, m_variableIndex, "CustomizableShaderTemplate::MaterialIntOperation::execute");
        if (!factory || static_cast<size_t>(m_variableIndex) >= intValues.size())
            return false;
        const PaletteArgb *const palette = factory->fetchPalette();
        const PackedArgb &entry = palette->getEntry(intValues[static_cast<size_t>(m_variableIndex)]);
        color = VectorArgb(entry);
        palette->release();
        return true;
    }

    int m_variableIndex = -1;                                                        // +4
};

class CustomizableShaderTemplate::AmbientMaterialIntOperation : public CustomizableShaderTemplate::MaterialIntOperation
{
public:
    AmbientMaterialIntOperation() {}
    virtual void execute(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, Material &material) const
    {
        VectorArgb color;
        if (lookupColor(intVariableFactoryVector, intValues, color))
            material.setAmbientColor(color);                                          // result written at the Material's offset 0
    }
    virtual char getKind() const { return 'A'; }
    void load_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_AMCL, "AmbientMaterialIntOperation::load_0000");
        const std::string variableName = iff.read_string();
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, true, paletteFileName.c_str(), defaultPaletteIndex);
    }
    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_AMCL, "AmbientMaterialIntOperation::load_0001");
        const std::string variableName = iff.read_string();
        const bool variableIsPrivate = iff.read_int8() != 0;
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, variableIsPrivate, paletteFileName.c_str(), defaultPaletteIndex);
    }
};

class CustomizableShaderTemplate::DiffuseMaterialIntOperation : public CustomizableShaderTemplate::MaterialIntOperation
{
public:
    DiffuseMaterialIntOperation() {}
    virtual void execute(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, Material &material) const
    {
        VectorArgb color;
        if (lookupColor(intVariableFactoryVector, intValues, color))
            material.setDiffuseColor(color);                                          // Material offset 0x10
    }
    virtual char getKind() const { return 'D'; }
    void load_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_DFCL, "DiffuseMaterialIntOperation::load_0000");
        const std::string variableName = iff.read_string();
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, true, paletteFileName.c_str(), defaultPaletteIndex);
    }
    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_DFCL, "DiffuseMaterialIntOperation::load_0001");
        const std::string variableName = iff.read_string();
        const bool variableIsPrivate = iff.read_int8() != 0;
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, variableIsPrivate, paletteFileName.c_str(), defaultPaletteIndex);
    }
};

class CustomizableShaderTemplate::EmissiveMaterialIntOperation : public CustomizableShaderTemplate::MaterialIntOperation
{
public:
    EmissiveMaterialIntOperation() {}
    virtual void execute(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, Material &material) const
    {
        VectorArgb color;
        if (lookupColor(intVariableFactoryVector, intValues, color))
            material.setEmissiveColor(color);                                         // Material offset 0x20
    }
    virtual char getKind() const { return 'E'; }
    // NOTE: enters 'DFCL', not 'EMCL' -- exactly what do (push 0x4446434c)
    void load_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_DFCL, "EmissiveMaterialIntOperation::load_0000");
        const std::string variableName = iff.read_string();
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, true, paletteFileName.c_str(), defaultPaletteIndex);
    }
    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_DFCL, "EmissiveMaterialIntOperation::load_0001");
        const std::string variableName = iff.read_string();
        const bool variableIsPrivate = iff.read_int8() != 0;
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, variableIsPrivate, paletteFileName.c_str(), defaultPaletteIndex);
    }
};

// =================================================================================================================================
// CustomizedMaterial
// =================================================================================================================================
class CustomizableShaderTemplate::CustomizedMaterial
{
public:
    // createIntOperation_0000 (version 0000) / createIntOperation_0001 (version 0001): choose the operation class by the next chunk's tag
    static MaterialIntOperation *createIntOperation_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        const Tag name = iff.getCurrentName();
        if (name == TAG_AMCL)
        {
            AmbientMaterialIntOperation *const operation = new AmbientMaterialIntOperation;
            operation->load_0000(iff, csTemplate);
            return operation;
        }
        if (name == TAG_DFCL)
        {
            DiffuseMaterialIntOperation *const operation = new DiffuseMaterialIntOperation;
            operation->load_0000(iff, csTemplate);
            return operation;
        }
        if (name == TAG_EMCL)
        {
            EmissiveMaterialIntOperation *const operation = new EmissiveMaterialIntOperation;
            operation->load_0000(iff, csTemplate);
            return operation;
        }
        Fatal("CustomizableShaderTemplate: unsupported material int operation [%s]", tagText(name).c_str());
        return nullptr;
    }
    static MaterialIntOperation *createIntOperation_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        const Tag name = iff.getCurrentName();
        if (name == TAG_AMCL)
        {
            AmbientMaterialIntOperation *const operation = new AmbientMaterialIntOperation;
            operation->load_0001(iff, csTemplate);
            return operation;
        }
        if (name == TAG_DFCL)
        {
            DiffuseMaterialIntOperation *const operation = new DiffuseMaterialIntOperation;
            operation->load_0001(iff, csTemplate);
            return operation;
        }
        if (name == TAG_EMCL)
        {
            EmissiveMaterialIntOperation *const operation = new EmissiveMaterialIntOperation;
            operation->load_0001(iff, csTemplate);
            return operation;
        }
        Fatal("CustomizableShaderTemplate: unsupported material int operation [%s]", tagText(name).c_str());
        return nullptr;
    }

    CustomizedMaterial() : m_materialTag(TAG_NONE) {}
    ~CustomizedMaterial()
    {
        for (IntOperationVector::iterator i = m_intOperationVector.begin(); i != m_intOperationVector.end(); ++i)
            delete *i;
    }

    void applyMaterial(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, StaticShader &shader) const
    {
        if (!shader.hasMaterial(m_materialTag))
            return;
        Material material;
        shader.getMaterial(m_materialTag, material);
        for (IntOperationVector::const_iterator i = m_intOperationVector.begin(); i != m_intOperationVector.end(); ++i)
            (*i)->execute(intVariableFactoryVector, intValues, material);
        shader.setMaterial(m_materialTag, material);
    }

    void load_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireForm(iff, TAG_ENTR, "CustomizedMaterial::load_0000");
        ShaderHost::requireChunk(iff, TAG_INFO, "CustomizedMaterial::load_0000");
        m_materialTag = iff.read_uint32();
        iff.exitChunk();
        while (!iff.atEndOfForm())
            m_intOperationVector.push_back(createIntOperation_0000(iff, csTemplate));
        iff.exitForm();
    }
    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireForm(iff, TAG_ENTR, "CustomizedMaterial::load_0001");
        ShaderHost::requireChunk(iff, TAG_INFO, "CustomizedMaterial::load_0001");
        m_materialTag = iff.read_uint32();
        iff.exitChunk();
        while (!iff.atEndOfForm())
            m_intOperationVector.push_back(createIntOperation_0001(iff, csTemplate));
        iff.exitForm();
    }

    Tag                                          getMaterialTag() const { return m_materialTag; }
    const std::vector<MaterialIntOperation *>   &getOperations() const { return m_intOperationVector; }

private:
    typedef std::vector<MaterialIntOperation *> IntOperationVector;
    CustomizedMaterial(const CustomizedMaterial &);
    CustomizedMaterial &operator=(const CustomizedMaterial &);

    Tag                m_materialTag;           // +0
    IntOperationVector m_intOperationVector;    // +4
};

// =================================================================================================================================
// TextureIntOperation: switches one of the shader's tagged textures to one of an array of textures
// =================================================================================================================================
class CustomizableShaderTemplate::TextureIntOperation
{
public:
    TextureIntOperation() : m_textureTag(TAG_NONE), m_baseTextureIndex(-1), m_textureCount(0), m_variableIndex(-1) {}

    void load_0000(Iff &iff, CustomizableShaderTemplate &csTemplate)                // the 0001 loader is the same function
    {
        ShaderHost::requireChunk(iff, TAG_TX1D, "TextureIntOperation::load");
        m_textureTag       = iff.read_uint32();
        m_baseTextureIndex = static_cast<int>(iff.read_int16());
        m_textureCount     = static_cast<int>(iff.read_int16());
        const std::string shortVariableName = iff.read_string();
        const bool variableIsPrivate        = iff.read_int8() != 0;
        const int defaultVariableIndex      = static_cast<int>(iff.read_int16());
        iff.exitChunk();
        m_variableIndex = csTemplate.submitRangedIntVariable(shortVariableName, variableIsPrivate, 0, defaultVariableIndex, m_textureCount);
    }
    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate) { load_0000(iff, csTemplate); }

    void applyCustomization(const CustomizableShaderTemplate &csTemplate, const IntVector &intValues, StaticShader &shader) const
    {
        if (!shader.hasTexture(m_textureTag) || m_textureCount < 1)
            return;
        if (m_variableIndex < 0 || static_cast<size_t>(m_variableIndex) >= intValues.size())
            return;
        int localArrayIndex = intValues[static_cast<size_t>(m_variableIndex)];
        if (localArrayIndex < 0)
            localArrayIndex = 0;
        else if (localArrayIndex > m_textureCount - 1)
            localArrayIndex = m_textureCount - 1;
        const Texture *const texture = csTemplate.fetchTexture(m_baseTextureIndex + localArrayIndex);
        if (texture)
        {
            shader.setTexture(m_textureTag, *texture);
            ShaderHost::services().textureRelease(texture);                          // Texture::release
        }
    }

    Tag getTextureTag() const { return m_textureTag; }
    int getBaseTextureIndex() const { return m_baseTextureIndex; }
    int getTextureCount() const { return m_textureCount; }
    int getVariableIndex() const { return m_variableIndex; }

private:
    TextureIntOperation(const TextureIntOperation &);
    TextureIntOperation &operator=(const TextureIntOperation &);

    Tag m_textureTag;        // +0
    int m_baseTextureIndex;  // +4
    int m_textureCount;      // +8
    int m_variableIndex;     // +0xc
};

// =================================================================================================================================
// TextureFactorIntOperation: sets a texture factor from a palette colour
// =================================================================================================================================
class CustomizableShaderTemplate::TextureFactorIntOperation
{
public:
    static TextureFactorIntOperation *create_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        TextureFactorIntOperation *const operation = new TextureFactorIntOperation();
        operation->load_0001(iff, csTemplate);
        return operation;
    }

    void applyCustomization(const IntVariableFactoryVector &intVariableFactoryVector, const IntVector &intValues, StaticShader &shader) const
    {
        if (!shader.hasTextureFactor(m_tfactorTag))
            return;
        typedef CustomizableShaderTemplate::PaletteColorVariableFactory Factory;
        const Factory *const factory = paletteFactoryAt<Factory>(intVariableFactoryVector, m_variableIndex, "CustomizableShaderTemplate::TextureFactorIntOperation::applyCustomization");
        if (!factory || static_cast<size_t>(m_variableIndex) >= intValues.size())
            return;
        const PaletteArgb *const palette = factory->fetchPalette();
        const PackedArgb &color = palette->getEntry(intValues[static_cast<size_t>(m_variableIndex)]);
        shader.setTextureFactor(m_tfactorTag, color.getArgb());
        palette->release();
    }

    Tag getTextureFactorTag() const { return m_tfactorTag; }
    int getVariableIndex() const { return m_variableIndex; }

private:
    TextureFactorIntOperation() : m_tfactorTag(TAG_NONE), m_variableIndex(-1) {}
    TextureFactorIntOperation(const TextureFactorIntOperation &);
    TextureFactorIntOperation &operator=(const TextureFactorIntOperation &);

    void load_0001(Iff &iff, CustomizableShaderTemplate &csTemplate)
    {
        ShaderHost::requireChunk(iff, TAG_PAL, "TextureFactorIntOperation::load_0001");
        const std::string variableName = iff.read_string();
        const bool variableIsPrivate = iff.read_int8() != 0;
        m_tfactorTag = iff.read_uint32();
        const std::string paletteFileName = iff.read_string();
        const int defaultPaletteIndex = iff.read_int32();
        iff.exitChunk();
        m_variableIndex = csTemplate.submitPaletteColorVariable(variableName, variableIsPrivate, paletteFileName.c_str(), defaultPaletteIndex);
    }

    Tag m_tfactorTag;     // +0
    int m_variableIndex;  // +4
};

// =================================================================================================================================
// CachedTexture
// =================================================================================================================================
class CustomizableShaderTemplate::CachedTexture
{
public:
    explicit CachedTexture(const char *texturePathName) : m_texturePathName(texturePathName, true), m_texture(nullptr) {}
    ~CachedTexture()
    {
        if (m_texture)
        {
            ShaderHost::services().textureRelease(m_texture);
            m_texture = nullptr;
        }
    }

    // fetch the cached reference on first use (TextureList::fetch(const char *)), then one reference more for the caller
    const Texture *fetchTexture() const
    {
        if (!m_texture)
            m_texture = ShaderHost::services().fetchTextureByName(m_texturePathName.getString());
        if (m_texture)
            ShaderHost::services().textureFetch(m_texture);
        return m_texture;
    }
    const char *getPathName() const { return m_texturePathName.getString(); }

private:
    CachedTexture(const CachedTexture &);
    CachedTexture &operator=(const CachedTexture &);

    PersistentCrcString   m_texturePathName;   // +0
    mutable const Texture *m_texture;          // +0x10
};

// =================================================================================================================================
// CustomizableShaderTemplate
// =================================================================================================================================
void CustomizableShaderTemplate::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("CustomizableShaderTemplate", true, static_cast<int>(sizeof(CustomizableShaderTemplate)), 0, 0, 0);
    ShaderTemplateList::registerShaderTemplateType(TAG_CSHD, create);
    ms_installed = true;
    ExitChain::add(remove, "CustomizableShaderTemplate");
}

void CustomizableShaderTemplate::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
    ShaderTemplateList::deregisterShaderTemplateType(TAG_CSHD);
    ms_installed = false;
}

void *CustomizableShaderTemplate::operator new(size_t)
{
    if (!ms_memoryBlockManager)
        Fatal("CustomizableShaderTemplate::operator new: CustomizableShaderTemplate::install has not been called");
    return ms_memoryBlockManager->allocate();
}

void CustomizableShaderTemplate::operator delete(void *data)
{
    if (!data)
        return;
    if (!ms_memoryBlockManager)
        Fatal("CustomizableShaderTemplate::operator delete: CustomizableShaderTemplate::install has not been called");
    ms_memoryBlockManager->free(data);
}

int CustomizableShaderTemplate::getCustomizationVariableCount() const
{
    return static_cast<int>(m_intVariableFactoryVector->size());
}

const std::string &CustomizableShaderTemplate::getCustomizationVariableName(int index) const
{
    return (*m_intVariableFactoryVector)[static_cast<size_t>(index)]->getVariableName();
}

bool CustomizableShaderTemplate::isCustomizationVariablePrivate(int index) const
{
    return (*m_intVariableFactoryVector)[static_cast<size_t>(index)]->isVariablePrivate();
}

CustomizationVariable *CustomizableShaderTemplate::createCustomizationVariable(int index) const
{
    return (*m_intVariableFactoryVector)[static_cast<size_t>(index)]->createCustomizationVariable();
}

bool CustomizableShaderTemplate::isOpaqueSolid() const { return m_baseShaderTemplate->isOpaqueSolid(); }
bool CustomizableShaderTemplate::isCollidable() const { return m_baseShaderTemplate->isCollidable(); }
bool CustomizableShaderTemplate::castsShadows() const { return m_baseShaderTemplate->castsShadows(); }

const Shader *CustomizableShaderTemplate::fetchShader() const
{
    Shader *const shader = new CustomizableShader(*this);       // allocate 0x1c bytes, ctor, ++users
    shader->fetch();
    return shader;
}

Shader *CustomizableShaderTemplate::fetchModifiableShader() const
{
    Shader *const shader = new CustomizableShader(*this);
    shader->fetch();
    return shader;
}

const std::string &CustomizableShaderTemplate::getIntVariableName(int index) const { return getCustomizationVariableName(index); }
bool CustomizableShaderTemplate::isIntVariablePrivate(int index) const { return isCustomizationVariablePrivate(index); }

// material customizations, then texture selections, then texture factors
void CustomizableShaderTemplate::applyShaderSettings(const IntVector &intValues, StaticShader &shader) const
{
    if (m_customizedMaterialVector)
        for (CustomizedMaterialVector::const_iterator i = m_customizedMaterialVector->begin(); i != m_customizedMaterialVector->end(); ++i)
            (*i)->applyMaterial(*m_intVariableFactoryVector, intValues, shader);

    if (m_textureIntOperationVector)
        for (TextureIntOperationVector::const_iterator i = m_textureIntOperationVector->begin(); i != m_textureIntOperationVector->end(); ++i)
            (*i)->applyCustomization(*this, intValues, shader);

    if (m_textureFactorIntOperationVector)
        for (TextureFactorIntOperationVector::const_iterator i = m_textureFactorIntOperationVector->begin(); i != m_textureFactorIntOperationVector->end(); ++i)
            (*i)->applyCustomization(*m_intVariableFactoryVector, intValues, shader);
}

// the caller gets one reference
const Texture *CustomizableShaderTemplate::fetchTexture(int templateTextureIndex) const
{
    if (!m_cachedTextureVector || templateTextureIndex < 0 || static_cast<size_t>(templateTextureIndex) >= m_cachedTextureVector->size())
    {
        Warning("CustomizableShaderTemplate::fetchTexture(%d) [%s]: no such cached texture", templateTextureIndex, getName().getString());
        return nullptr;
    }
    return (*m_cachedTextureVector)[static_cast<size_t>(templateTextureIndex)]->fetchTexture();
}

bool CustomizableShaderTemplate::getHueInfo(const IntVector &intValues, StringVector &variableNames, PackedArgbVector &colors) const
{
    variableNames.clear();
    colors.clear();

    int index = 0;
    for (IntVariableFactoryVector::const_iterator it = m_intVariableFactoryVector->begin(); it != m_intVariableFactoryVector->end(); ++it, ++index)
    {
        const PaletteColorVariableFactory *const factory = dynamic_cast<const PaletteColorVariableFactory *>(*it);
        if (!factory)
            continue;
        const PaletteArgb *const palette = factory->fetchPalette();
        const int paletteIndex = static_cast<size_t>(index) < intValues.size() ? intValues[static_cast<size_t>(index)] : 0;
        colors.push_back(palette->getEntry(paletteIndex));
        variableNames.push_back(&factory->getVariableName());
        palette->release();
    }
    return !variableNames.empty();
}

ShaderTemplate *CustomizableShaderTemplate::create(const CrcString &name, Iff &iff)
{
    return new CustomizableShaderTemplate(name, iff);              // allocate; if (p) ctor(p, name, iff)
}

CustomizableShaderTemplate::CustomizableShaderTemplate(const CrcString &name, Iff &iff)
    : ShaderTemplate(name), m_baseShaderTemplate(nullptr), m_intVariableFactoryVector(new IntVariableFactoryVector()), m_customizedMaterialVector(nullptr),
      m_textureIntOperationVector(nullptr), m_textureFactorIntOperationVector(nullptr), m_cachedTextureVector(nullptr)
{
    ShaderHost::requireForm(iff, TAG_CSHD, "CustomizableShaderTemplate");
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        Fatal("CustomizableShaderTemplate [%s]: unsupported version [%s]", name.getString(), tagText(version).c_str());
    iff.exitForm();
}

CustomizableShaderTemplate::~CustomizableShaderTemplate()
{
    deleteAll(m_cachedTextureVector);
    deleteAll(m_textureFactorIntOperationVector);
    deleteAll(m_textureIntOperationVector);
    deleteAll(m_customizedMaterialVector);
    deleteAll(m_intVariableFactoryVector);
    if (m_baseShaderTemplate)
    {
        m_baseShaderTemplate->release();
        m_baseShaderTemplate = nullptr;
    }
}

void CustomizableShaderTemplate::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "CustomizableShaderTemplate::load_0000");

    //-- the base shader template (an inline SSHT/SWSH/... form or a NAME chunk)
    m_baseShaderTemplate = ShaderTemplateList::fetch(iff);

    //-- material customizations
    if (iff.enterForm(TAG_MATR))
    {
        m_customizedMaterialVector = new CustomizedMaterialVector();
        while (!iff.atEndOfForm())
        {
            CustomizedMaterial *const customizedMaterial = new CustomizedMaterial();
            customizedMaterial->load_0000(iff, *this);
            m_customizedMaterialVector->push_back(customizedMaterial);
        }
        iff.exitForm();
    }

    //-- texture customizations
    if (iff.enterForm(TAG_TXTR))
    {
        ShaderHost::requireChunk(iff, TAG_DATA, "CustomizableShaderTemplate::load_0000");
        const int textureCount = static_cast<int>(iff.read_int16());
        m_cachedTextureVector = new CachedTextureVector(static_cast<size_t>(textureCount > 0 ? textureCount : 0), nullptr);
        for (int i = 0; i < textureCount; ++i)
        {
            const std::string texturePathName = iff.read_string();
            (*m_cachedTextureVector)[static_cast<size_t>(i)] = new CachedTexture(texturePathName.c_str());
        }
        iff.exitChunk();

        ShaderHost::requireForm(iff, TAG_CUST, "CustomizableShaderTemplate::load_0000");
        m_textureIntOperationVector = new TextureIntOperationVector();
        while (!iff.atEndOfForm())
        {
            TextureIntOperation *const newOperation = new TextureIntOperation();
            newOperation->load_0000(iff, *this);
            m_textureIntOperationVector->push_back(newOperation);
        }
        iff.exitForm();

        iff.exitForm();
    }

    //-- texture factor customizations: 0000 knows the form but loads nothing from it
    if (iff.enterForm(TAG_TFAC))
        iff.exitForm();

    iff.exitForm();
}

void CustomizableShaderTemplate::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "CustomizableShaderTemplate::load_0001");

    m_baseShaderTemplate = ShaderTemplateList::fetch(iff);

    if (iff.enterForm(TAG_MATR))
    {
        if (!m_customizedMaterialVector)
            m_customizedMaterialVector = new CustomizedMaterialVector();
        while (!iff.atEndOfForm())
        {
            CustomizedMaterial *const customizedMaterial = new CustomizedMaterial();
            customizedMaterial->load_0001(iff, *this);
            m_customizedMaterialVector->push_back(customizedMaterial);
        }
        iff.exitForm();
    }

    if (iff.enterForm(TAG_TXTR))
    {
        ShaderHost::requireChunk(iff, TAG_DATA, "CustomizableShaderTemplate::load_0001");
        const int textureCount = static_cast<int>(iff.read_int16());
        if (!m_cachedTextureVector)
            m_cachedTextureVector = new CachedTextureVector(static_cast<size_t>(textureCount > 0 ? textureCount : 0), nullptr);
        for (int i = 0; i < textureCount; ++i)
        {
            const std::string texturePathName = iff.read_string();
            (*m_cachedTextureVector)[static_cast<size_t>(i)] = new CachedTexture(texturePathName.c_str());
        }
        iff.exitChunk();

        ShaderHost::requireForm(iff, TAG_CUST, "CustomizableShaderTemplate::load_0001");
        if (!m_textureIntOperationVector)
            m_textureIntOperationVector = new TextureIntOperationVector();
        while (!iff.atEndOfForm())
        {
            TextureIntOperation *const newOperation = new TextureIntOperation();
            newOperation->load_0001(iff, *this);
            m_textureIntOperationVector->push_back(newOperation);
        }
        iff.exitForm();

        iff.exitForm();
    }

    if (iff.enterForm(TAG_TFAC))
    {
        if (!m_textureFactorIntOperationVector)
            m_textureFactorIntOperationVector = new TextureFactorIntOperationVector();
        while (!iff.atEndOfForm())
            m_textureFactorIntOperationVector->push_back(TextureFactorIntOperation::create_0001(iff, *this));
        iff.exitForm();
    }

    iff.exitForm();
}

// returns the index of the (name, private) variable, creating a ranged one if it does not exist.  An existing variable is returned as it
// is, whatever its type (the retail code does not check).
int CustomizableShaderTemplate::submitRangedIntVariable(const std::string &variableName, bool variableIsPrivate, int minValueInclusive, int defaultValue, int maxValueExclusive)
{
    IntVariableFactory *existing = nullptr;
    int                 variableIndex = -1;
    if (findIntVariable(variableName, variableIsPrivate, variableIndex, existing))
        return variableIndex;
    m_intVariableFactoryVector->push_back(new RangedIntVariableFactory(variableName, variableIsPrivate, minValueInclusive, defaultValue, maxValueExclusive));
    return static_cast<int>(m_intVariableFactoryVector->size()) - 1;
}

int CustomizableShaderTemplate::submitPaletteColorVariable(const std::string &variableName, bool variableIsPrivate, const char *palettePathName, int defaultValue)
{
    IntVariableFactory *existing = nullptr;
    int                 variableIndex = -1;
    if (findIntVariable(variableName, variableIsPrivate, variableIndex, existing))
        return variableIndex;
    m_intVariableFactoryVector->push_back(new PaletteColorVariableFactory(variableName, variableIsPrivate, TemporaryCrcString(palettePathName, true), defaultValue));
    return static_cast<int>(m_intVariableFactoryVector->size()) - 1;
}

// linear search by (name bytes, private flag)
bool CustomizableShaderTemplate::findIntVariable(const std::string &variableName, bool variableIsPrivate, int &index, IntVariableFactory *&variableFactory)
{
    index = 0;
    for (IntVariableFactoryVector::iterator it = m_intVariableFactoryVector->begin(); it != m_intVariableFactoryVector->end(); ++it, ++index)
    {
        if (variableName == (*it)->getVariableName() && variableIsPrivate == (*it)->isVariablePrivate())
        {
            variableFactory = *it;
            return true;
        }
    }
    index = -1;
    variableFactory = nullptr;
    return false;
}

// =================================================================================================================================
// helpers (no original counterpart)
// =================================================================================================================================
CustomizableShaderTemplate::IntVariableInfo CustomizableShaderTemplate::getIntVariableInfo(int index) const
{
    IntVariableInfo info;
    const IntVariableFactory *const factory = (*m_intVariableFactoryVector)[static_cast<size_t>(index)];
    info.name = factory->getVariableName();
    info.isPrivate = factory->isVariablePrivate();
    info.minValueInclusive = 0;
    info.maxValueExclusive = 0;
    if (const PaletteColorVariableFactory *const palette = dynamic_cast<const PaletteColorVariableFactory *>(factory))
    {
        info.kind = IVK_paletteColor;
        info.defaultValue = palette->getDefaultPaletteEntryIndex();
        info.palettePathName = palette->getPalette()->getName().getString();
    }
    else
    {
        const RangedIntVariableFactory *const ranged = static_cast<const RangedIntVariableFactory *>(factory);
        info.kind = IVK_rangedInt;
        info.minValueInclusive = ranged->getMinValueInclusive();
        info.defaultValue = ranged->getDefaultValue();
        info.maxValueExclusive = ranged->getMaxValueExclusive();
    }
    return info;
}

int CustomizableShaderTemplate::getCustomizedMaterialCount() const { return m_customizedMaterialVector ? static_cast<int>(m_customizedMaterialVector->size()) : 0; }

CustomizableShaderTemplate::MaterialInfo CustomizableShaderTemplate::getMaterialInfo(int index) const
{
    const CustomizedMaterial *const material = (*m_customizedMaterialVector)[static_cast<size_t>(index)];
    MaterialInfo info;
    info.materialTag = material->getMaterialTag();
    for (size_t i = 0; i < material->getOperations().size(); ++i)
    {
        MaterialOperationInfo op;
        op.kind = material->getOperations()[i]->getKind();
        op.variableIndex = material->getOperations()[i]->getVariableIndex();
        info.operations.push_back(op);
    }
    return info;
}

int CustomizableShaderTemplate::getTextureIntOperationCount() const { return m_textureIntOperationVector ? static_cast<int>(m_textureIntOperationVector->size()) : 0; }

CustomizableShaderTemplate::TextureOperationInfo CustomizableShaderTemplate::getTextureIntOperationInfo(int index) const
{
    const TextureIntOperation *const op = (*m_textureIntOperationVector)[static_cast<size_t>(index)];
    TextureOperationInfo info;
    info.textureTag = op->getTextureTag();
    info.baseTextureIndex = op->getBaseTextureIndex();
    info.textureCount = op->getTextureCount();
    info.variableIndex = op->getVariableIndex();
    return info;
}

int CustomizableShaderTemplate::getTextureFactorIntOperationCount() const { return m_textureFactorIntOperationVector ? static_cast<int>(m_textureFactorIntOperationVector->size()) : 0; }

CustomizableShaderTemplate::TextureFactorOperationInfo CustomizableShaderTemplate::getTextureFactorIntOperationInfo(int index) const
{
    const TextureFactorIntOperation *const op = (*m_textureFactorIntOperationVector)[static_cast<size_t>(index)];
    TextureFactorOperationInfo info;
    info.textureFactorTag = op->getTextureFactorTag();
    info.variableIndex = op->getVariableIndex();
    return info;
}

int CustomizableShaderTemplate::getCachedTextureCount() const { return m_cachedTextureVector ? static_cast<int>(m_cachedTextureVector->size()) : 0; }

const char *CustomizableShaderTemplate::getCachedTexturePathName(int index) const
{
    return (*m_cachedTextureVector)[static_cast<size_t>(index)]->getPathName();
}
