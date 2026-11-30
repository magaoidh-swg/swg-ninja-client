// ShaderImplementation.cpp -- see ShaderImplementation.h for the layouts.
#include "ShaderImplementation.h"
#include "LessPointerComparator.h"

#include "Fatal.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "Iff.h"
#include "ShaderCapability.h"
#include "ShaderHost.h"
#include "ShaderImplementationList.h"

#include <atomic>
#include <cstring>
#include <map>
#include <mutex>

namespace
{
    const Tag TAG_IMPL = TAG_STR("IMPL");
    const Tag TAG_PASS = TAG_STR("PASS");
    const Tag TAG_STAG = TAG_STR("STAG");
    const Tag TAG_PFFP = TAG_STR("PFFP");
    const Tag TAG_PVSH = TAG_STR("PVSH");
    const Tag TAG_PPSH = TAG_STR("PPSH");
    const Tag TAG_PTXM = TAG_STR("PTXM");
    const Tag TAG_PSHP = TAG_STR("PSHP");
    const Tag TAG_SCAP = TAG_STR("SCAP");
    const Tag TAG_OPTN = TAG_STR("OPTN");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_PSRC = TAG_STR("PSRC");
    const Tag TAG_PEXE = TAG_STR("PEXE");
    const Tag TAG_MAIN = TAG_STR("MAIN");
    const Tag TAG_ALPH = TAG_STR("ALPH");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");
    const Tag TAG_0004 = TAG_STR("0004");
    const Tag TAG_0005 = TAG_STR("0005");
    const Tag TAG_0006 = TAG_STR("0006");
    const Tag TAG_0007 = TAG_STR("0007");
    const Tag TAG_0008 = TAG_STR("0008");
    const Tag TAG_0009 = TAG_STR("0009");

    std::atomic<int> s_unknownVersions(0);
    std::atomic<int> s_liveImplementations(0);

    // The retail Iff::getCurrentName(), at the end of a form, would read the next sibling; ours throws. A version switch with no child left
    // takes the default (silent) branch.
    Tag currentNameOrZero(Iff &iff)
    {
        if (iff.atEndOfForm()) return 0;
        return iff.getCurrentName();
    }

    // only formats the location in retail (no report): the unknown form is skipped by the caller's exitForm.
    void noteUnknownVersion() { ++s_unknownVersions; }

    template <class T> void readEnum(Iff &iff, T &out) { out = static_cast<T>(iff.read_int8()); }   // the stored byte is sign-extended
    template <class T> void readEnumU(Iff &iff, T &out) { out = static_cast<T>(iff.read_uint8()); }
    void readBool(Iff &iff, bool &out) { out = iff.read_uint8() != 0; }
}

// =================================================================================================================================
// graphics data base destructors (vtable slot 0 only)
ShaderImplementationGraphicsData::~ShaderImplementationGraphicsData() {}
ShaderImplementationPassVertexShaderGraphicsData::~ShaderImplementationPassVertexShaderGraphicsData() {}
ShaderImplementationPassPixelShaderProgramGraphicsData::~ShaderImplementationPassPixelShaderProgramGraphicsData() {}

// =================================================================================================================================
// ShaderImplementationPassFixedFunctionPipeline
ShaderImplementationPassFixedFunctionPipeline::ShaderImplementationPassFixedFunctionPipeline(Iff &iff, bool old)
    : m_lighting(false), m_lightingSpecularEnable(false), m_lightingColorVertex(false), m_deprecated_lightingMaterialTag(0),
      m_lightingAmbientColorSource(MS_Material), m_lightingDiffuseColorSource(MS_Material),
      m_lightingSpecularColorSource(MS_Material), m_lightingEmissiveColorSource(MS_Material)
{
    if (old)
        load_old(iff);
    else
        load(iff);
}

ShaderImplementationPassFixedFunctionPipeline::~ShaderImplementationPassFixedFunctionPipeline() {}

void ShaderImplementationPassFixedFunctionPipeline::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_PFFP, "ShaderImplementationPassFixedFunctionPipeline::load");
    const Tag version = currentNameOrZero(iff);
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        noteUnknownVersion();
    iff.exitForm();
}

void ShaderImplementationPassFixedFunctionPipeline::load_old(Iff &iff)
{
    readBool(iff, m_lighting);
    readBool(iff, m_lightingSpecularEnable);
    readBool(iff, m_lightingColorVertex);
    m_deprecated_lightingMaterialTag = iff.read_uint32();
    m_lightingAmbientColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingDiffuseColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingSpecularColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingEmissiveColorSource = static_cast<MaterialSource>(iff.read_uint8());
}

void ShaderImplementationPassFixedFunctionPipeline::load_0000(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0000, "FFP::load_0000");
    load_old(iff);
    iff.exitChunk();
}

void ShaderImplementationPassFixedFunctionPipeline::load_0001(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0001, "FFP::load_0001");
    readBool(iff, m_lighting);
    readBool(iff, m_lightingSpecularEnable);
    readBool(iff, m_lightingColorVertex);
    m_lightingAmbientColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingDiffuseColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingSpecularColorSource = static_cast<MaterialSource>(iff.read_uint8());
    m_lightingEmissiveColorSource = static_cast<MaterialSource>(iff.read_uint8());
    iff.exitChunk();
}

// =================================================================================================================================
// ShaderImplementationPassVertexShader
namespace
{
    typedef LessPointerComparator CrcPtrLess;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<const CrcString *, ShaderImplementationPassVertexShader *, CrcPtrLess> VertexShaderMap;
    VertexShaderMap &vertexShaderMap() { static VertexShaderMap m; return m; }
    std::recursive_mutex &vertexShaderMutex() { static std::recursive_mutex m; return m; }
}

const ShaderImplementationPassVertexShader *ShaderImplementationPassVertexShader::fetch(const char *filename) { return fetch(filename, true); }
const ShaderImplementationPassVertexShader *ShaderImplementationPassVertexShader::fetchNoCreate(const char *filename) { return fetch(filename, false); }

const ShaderImplementationPassVertexShader *ShaderImplementationPassVertexShader::fetch(const char *filename, bool create)
{
    TemporaryCrcString crcFileName(filename, true);
    std::lock_guard<std::recursive_mutex> lock(vertexShaderMutex());
    VertexShaderMap::iterator i = vertexShaderMap().find(&crcFileName);
    if (i != vertexShaderMap().end())
    {
        i->second->fetch();
        return i->second;
    }
    if (create)
        return new ShaderImplementationPassVertexShader(crcFileName);
    return nullptr;
}

void ShaderImplementationPassVertexShader::reportDangling() {}
int ShaderImplementationPassVertexShader::liveCount() { std::lock_guard<std::recursive_mutex> lock(vertexShaderMutex()); return static_cast<int>(vertexShaderMap().size()); }

ShaderImplementationPassVertexShader::ShaderImplementationPassVertexShader(const CrcString &fileName)
    : m_referenceCount(1), m_fileName(fileName), m_text(nullptr), m_textLength(0), m_graphicsData(nullptr)
{
    const ShaderHost::Services &s = ShaderHost::services();
    if (s.loadAllAssetsRegardlessOfShaderCapability || s.getShaderCapability() > 0x100)
    {
        load(fileName);
        m_graphicsData = s.createVertexShaderData(*this);
    }
    vertexShaderMap().insert(std::make_pair(static_cast<const CrcString *>(&m_fileName), this));   // inserts after the load
}

ShaderImplementationPassVertexShader::~ShaderImplementationPassVertexShader()
{
    vertexShaderMap().erase(&m_fileName);    // erases by key first
    delete[] m_text;                         // then frees the text
    delete m_graphicsData;                   // and the graphics data (virtual deleting dtor)
}

void ShaderImplementationPassVertexShader::fetch() const { ++m_referenceCount; }

void ShaderImplementationPassVertexShader::release() const
{
    std::lock_guard<std::recursive_mutex> lock(vertexShaderMutex());
    if (--m_referenceCount <= 0)
        delete this;
}

void ShaderImplementationPassVertexShader::load(const CrcString &fileName)
{
    std::vector<uint8_t> bytes;
    if (!ShaderHost::services().loadFile(fileName.getString(), bytes))
        Fatal("vertex shader program %s could not be opened", fileName.getString());
    m_textLength = static_cast<int>(bytes.size());
    m_text = new char[bytes.size() + 1];
    if (!bytes.empty())
        std::memcpy(m_text, &bytes[0], bytes.size());
    m_text[bytes.size()] = '\0';
}

// =================================================================================================================================
// ShaderImplementationPassStage
ShaderImplementationPassStage::ShaderImplementationPassStage(Iff &iff)
    : m_colorOperation(TO_modulate), m_colorArgument0(TA_temp), m_colorArgument0Complement(false), m_colorArgument0AlphaReplicate(false),
      m_colorArgument1(TA_current), m_colorArgument1Complement(false), m_colorArgument1AlphaReplicate(false),
      m_colorArgument2(TA_texture), m_colorArgument2Complement(false), m_colorArgument2AlphaReplicate(false),
      m_alphaOperation(TO_modulate), m_alphaArgument0(TA_temp), m_alphaArgument0Complement(false),
      m_alphaArgument1(TA_current), m_alphaArgument1Complement(false), m_alphaArgument2(TA_texture), m_alphaArgument2Complement(false),
      m_resultArgument(TA_current), m_textureTag(0), m_textureCoordinateSetTag(0),
      m_textureAddressU(TA_invalid), m_textureAddressV(TA_invalid), m_textureAddressW(TA_invalid),
      m_textureMipFilter(TF_invalid), m_textureMinificationFilter(TF_invalid), m_textureMagnificationFilter(TF_invalid),
      m_textureCoordinateGeneration(CG_passThru)
{
    load(iff);
}

ShaderImplementationPassStage::~ShaderImplementationPassStage() {}

void ShaderImplementationPassStage::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_STAG, "ShaderImplementationPassStage::load");
    const Tag version = currentNameOrZero(iff);
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        noteUnknownVersion();
    iff.exitForm();
}

void ShaderImplementationPassStage::load_0000(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0000, "STAG::load_0000");
    readEnumU(iff, m_colorOperation);
    readEnumU(iff, m_colorArgument0);  readBool(iff, m_colorArgument0Complement);  readBool(iff, m_colorArgument0AlphaReplicate);
    readEnumU(iff, m_colorArgument1);  readBool(iff, m_colorArgument1Complement);  readBool(iff, m_colorArgument1AlphaReplicate);
    readEnumU(iff, m_colorArgument2);  readBool(iff, m_colorArgument2Complement);  readBool(iff, m_colorArgument2AlphaReplicate);
    readEnumU(iff, m_alphaOperation);
    readEnumU(iff, m_alphaArgument0);  readBool(iff, m_alphaArgument0Complement);
    readEnumU(iff, m_alphaArgument1);  readBool(iff, m_alphaArgument1Complement);
    readEnumU(iff, m_alphaArgument2);  readBool(iff, m_alphaArgument2Complement);
    readEnumU(iff, m_resultArgument);
    m_textureTag = iff.read_uint32();
    m_textureCoordinateSetTag = iff.read_uint32();
    readEnumU(iff, m_textureAddressU);  readEnumU(iff, m_textureAddressV);  readEnumU(iff, m_textureAddressW);
    readEnumU(iff, m_textureMipFilter); readEnumU(iff, m_textureMinificationFilter); readEnumU(iff, m_textureMagnificationFilter);
    readEnumU(iff, m_textureCoordinateGeneration);
    iff.exitChunk();
}

void ShaderImplementationPassStage::load_0001(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0001, "STAG::load_0001");
    readEnumU(iff, m_colorOperation);
    readEnumU(iff, m_colorArgument0);  readBool(iff, m_colorArgument0Complement);  readBool(iff, m_colorArgument0AlphaReplicate);
    readEnumU(iff, m_colorArgument1);  readBool(iff, m_colorArgument1Complement);  readBool(iff, m_colorArgument1AlphaReplicate);
    readEnumU(iff, m_colorArgument2);  readBool(iff, m_colorArgument2Complement);  readBool(iff, m_colorArgument2AlphaReplicate);
    readEnumU(iff, m_alphaOperation);
    readEnumU(iff, m_alphaArgument0);  readBool(iff, m_alphaArgument0Complement);
    readEnumU(iff, m_alphaArgument1);  readBool(iff, m_alphaArgument1Complement);
    readEnumU(iff, m_alphaArgument2);  readBool(iff, m_alphaArgument2Complement);
    readEnumU(iff, m_resultArgument);
    m_textureTag = iff.read_uint32();
    m_textureCoordinateSetTag = iff.read_uint32();
    readEnumU(iff, m_textureCoordinateGeneration);
    iff.exitChunk();
}

// =================================================================================================================================
// ShaderImplementationPassPixelShaderTextureSampler
ShaderImplementationPassPixelShaderTextureSampler::ShaderImplementationPassPixelShaderTextureSampler(Iff &iff)
    : m_textureIndex(0), m_textureTag(0),
      m_textureAddressU(ShaderImplementationPassStage::TA_invalid), m_textureAddressV(ShaderImplementationPassStage::TA_invalid),
      m_textureAddressW(ShaderImplementationPassStage::TA_invalid), m_textureMipFilter(ShaderImplementationPassStage::TF_invalid),
      m_textureMinificationFilter(ShaderImplementationPassStage::TF_invalid), m_textureMagnificationFilter(ShaderImplementationPassStage::TF_invalid)
{
    load(iff);
}

ShaderImplementationPassPixelShaderTextureSampler::~ShaderImplementationPassPixelShaderTextureSampler() {}

void ShaderImplementationPassPixelShaderTextureSampler::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_PTXM, "ShaderImplementationPassPixelShaderTextureSampler::load");
    const Tag version = currentNameOrZero(iff);
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    else
        noteUnknownVersion();
    iff.exitForm();
}

void ShaderImplementationPassPixelShaderTextureSampler::load_0000(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0000, "PTXM::load_0000");
    m_textureIndex = iff.read_int8();
    m_textureTag = iff.read_uint32();
    iff.read_uint32();                       // texture coordinate set tag (ignored)
    readEnumU(iff, m_textureAddressU); readEnumU(iff, m_textureAddressV); readEnumU(iff, m_textureAddressW);
    readEnumU(iff, m_textureMipFilter); readEnumU(iff, m_textureMinificationFilter); readEnumU(iff, m_textureMagnificationFilter);
    iff.read_uint8();                        // coordinate generation (ignored)
    iff.exitChunk();
}

void ShaderImplementationPassPixelShaderTextureSampler::load_0001(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0001, "PTXM::load_0001");
    m_textureIndex = iff.read_int8();
    m_textureTag = iff.read_uint32();
    iff.read_uint32();                       // texture coordinate set tag (ignored)
    iff.read_uint8();                        // coordinate generation (ignored)
    iff.exitChunk();
}

void ShaderImplementationPassPixelShaderTextureSampler::load_0002(Iff &iff)
{
    ShaderHost::requireChunk(iff, TAG_0002, "PTXM::load_0002");
    m_textureIndex = iff.read_int8();
    m_textureTag = iff.read_uint32();
    iff.exitChunk();
}

// =================================================================================================================================
// ShaderImplementationPassPixelShaderProgram
namespace
{
    typedef std::map<const CrcString *, ShaderImplementationPassPixelShaderProgram *, CrcPtrLess> ProgramMap;
    ProgramMap &programMap() { static ProgramMap m; return m; }
    std::recursive_mutex &programMutex() { static std::recursive_mutex m; return m; }
}

const ShaderImplementationPassPixelShaderProgram *ShaderImplementationPassPixelShaderProgram::fetch(const char *fileName) { return fetch(fileName, true); }
const ShaderImplementationPassPixelShaderProgram *ShaderImplementationPassPixelShaderProgram::fetchNoCreate(const char *fileName) { return fetch(fileName, false); }

const ShaderImplementationPassPixelShaderProgram *ShaderImplementationPassPixelShaderProgram::fetch(const char *fileName, bool create)
{
    TemporaryCrcString crcFileName(fileName, true);
    std::lock_guard<std::recursive_mutex> lock(programMutex());
    ProgramMap::iterator i = programMap().find(&crcFileName);
    if (i != programMap().end())
    {
        i->second->fetch();
        return i->second;
    }
    if (create)
        return new ShaderImplementationPassPixelShaderProgram(crcFileName);
    return nullptr;
}

int ShaderImplementationPassPixelShaderProgram::liveCount() { std::lock_guard<std::recursive_mutex> lock(programMutex()); return static_cast<int>(programMap().size()); }

ShaderImplementationPassPixelShaderProgram::ShaderImplementationPassPixelShaderProgram(const CrcString &fileName)
    : m_referenceCount(1), m_fileName(fileName), m_exe(nullptr), m_graphicsData(nullptr), m_exeLength(0)
{
    const ShaderHost::Services &s = ShaderHost::services();
    if (s.loadAllAssetsRegardlessOfShaderCapability || s.getShaderCapability() > 0x100)
    {
        std::vector<uint8_t> bytes;
        if (!s.loadFile(fileName.getString(), bytes))
            Fatal("pixel shader program %s could not be opened", fileName.getString());
        Iff iff(bytes);
        load(iff);
        m_graphicsData = s.createPixelShaderProgramData(*this);
    }
    programMap().insert(std::make_pair(static_cast<const CrcString *>(&m_fileName), this));
}

ShaderImplementationPassPixelShaderProgram::~ShaderImplementationPassPixelShaderProgram()
{
    programMap().erase(&m_fileName);
    delete[] m_exe;
    delete m_graphicsData;
}

void ShaderImplementationPassPixelShaderProgram::fetch() const { ++m_referenceCount; }

void ShaderImplementationPassPixelShaderProgram::release() const
{
    std::lock_guard<std::recursive_mutex> lock(programMutex());
    if (--m_referenceCount <= 0)
        delete this;
}

int ShaderImplementationPassPixelShaderProgram::getVersionMajor() const { return m_exe ? static_cast<int>((m_exe[0] >> 8) & 0xff) : 0; }
int ShaderImplementationPassPixelShaderProgram::getVersionMinor() const { return m_exe ? static_cast<int>(m_exe[0] & 0xff) : 0; }

void ShaderImplementationPassPixelShaderProgram::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_PSHP, "ShaderImplementationPassPixelShaderProgram::load");
    const Tag version = currentNameOrZero(iff);
    if (version == TAG_0000)
        load_0000(iff);
    else
        noteUnknownVersion();
    iff.exitForm();
}

void ShaderImplementationPassPixelShaderProgram::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "PSHP::load_0000");
    ShaderHost::requireChunk(iff, TAG_PSRC, "PSHP::load_0000");     // source text, skipped
    iff.exitChunk();
    ShaderHost::requireChunk(iff, TAG_PEXE, "PSHP::load_0000");
    const size_t words = iff.getChunkLengthLeft() / 4;
    m_exeLength = static_cast<int>(words);
    m_exe = new uint32_t[words ? words : 1];
    for (size_t i = 0; i < words; ++i)
        m_exe[i] = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}

// =================================================================================================================================
// ShaderImplementationPassPixelShader
ShaderImplementationPassPixelShader::ShaderImplementationPassPixelShader(Iff &iff)
    : m_program(nullptr), m_textureSamplers(new TextureSamplers), m_maxTextureSampler(-1)
{
    load(iff);
}

ShaderImplementationPassPixelShader::~ShaderImplementationPassPixelShader()
{
    for (size_t i = 0; i < m_textureSamplers->size(); ++i)
        delete (*m_textureSamplers)[i];
    if (m_program)
        m_program->release();
    delete m_textureSamplers;
}

void ShaderImplementationPassPixelShader::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_PPSH, "ShaderImplementationPassPixelShader::load");
    const Tag version = currentNameOrZero(iff);
    if (version == TAG_0001)
        load_0001(iff);
    else
        noteUnknownVersion();
    iff.exitForm();
}

void ShaderImplementationPassPixelShader::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "PPSH::load_0001");
    ShaderHost::requireChunk(iff, TAG_DATA, "PPSH::load_0001");
    const int numberOfTextureSamplers = iff.read_int8();
    const std::string name = iff.read_string();
    m_program = ShaderImplementationPassPixelShaderProgram::fetch(name.c_str());
    iff.exitChunk();
    m_textureSamplers->reserve(static_cast<size_t>(numberOfTextureSamplers > 0 ? numberOfTextureSamplers : 0));
    for (int i = 0; i < numberOfTextureSamplers; ++i)
    {
        TextureSampler *sampler = new TextureSampler(iff);
        m_textureSamplers->push_back(sampler);
        if (sampler->m_textureIndex > m_maxTextureSampler)
            m_maxTextureSampler = sampler->m_textureIndex;
    }
    iff.exitForm();
}

bool ShaderImplementationPassPixelShader::usesTexture(Tag textureTag) const
{
    for (size_t i = 0; i < m_textureSamplers->size(); ++i)
        if ((*m_textureSamplers)[i]->usesTexture(textureTag))
            return true;
    return false;
}

// =================================================================================================================================
// ShaderImplementationPass
ShaderImplementationPass::ShaderImplementationPass(Iff &iff)
    : m_fixedFunctionPipeline(nullptr), m_vertexShader(nullptr), m_stage(nullptr), m_pixelShader(nullptr),
      m_shadeMode(SM_Gouraud), m_fogMode(FM_Normal), m_ditherEnable(false), m_zEnable(true), m_zWrite(true), m_zCompare(C_LessOrEqual),
      m_alphaBlendEnable(true), m_alphaBlendOperation(BO_Add), m_alphaBlendSource(B_SourceAlpha), m_alphaBlendDestination(B_InverseSourceAlpha),
      m_alphaTestEnable(false), m_alphaTestReferenceValueTag(0), m_alphaTestFunction(C_Greater), m_writeEnable(0xf),
      m_textureFactorTag(0), m_textureFactorTag2(0), m_textureScrollTag(0), m_stencilEnable(false), m_stencilTwoSidedMode(false),
      m_stencilReferenceValueTag(0), m_stencilCompareFunction(C_Greater), m_stencilPassOperation(SO_Keep), m_stencilZFailOperation(SO_Keep),
      m_stencilFailOperation(SO_Keep), m_stencilCounterClockwiseCompareFunction(C_Greater), m_stencilCounterClockwisePassOperation(SO_Keep),
      m_stencilCounterClockwiseZFailOperation(SO_Keep), m_stencilCounterClockwiseFailOperation(SO_Keep),
      m_stencilWriteMask(0), m_stencilMask(0), m_materialTag(0)
{
    load(iff);
}

ShaderImplementationPass::~ShaderImplementationPass()
{
    if (m_stage)
    {
        for (size_t i = 0; i < m_stage->size(); ++i)
            delete (*m_stage)[i];
        delete m_stage;
    }
    if (m_vertexShader)
        m_vertexShader->release();
    delete m_pixelShader;
    delete m_fixedFunctionPipeline;
}

void ShaderImplementationPass::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_PASS, "ShaderImplementationPass::load");
    switch (currentNameOrZero(iff))
    {
        case TAG_0000: load_0000(iff); break;
        case TAG_0001: load_0001(iff); break;
        case TAG_0002: load_0002(iff); break;
        case TAG_0003: load_0003(iff); break;
        case TAG_0004: load_0004(iff); break;
        case TAG_0005: load_0005(iff); break;
        case TAG_0006: load_0006(iff); break;
        case TAG_0007: load_0007(iff); break;
        case TAG_0008: load_0008(iff); break;
        case TAG_0009: load_0009(iff); break;
        default: noteUnknownVersion(); break;     // retail: only formats a location string; the PASS stays at its defaults
    }
    iff.exitForm();
}

bool ShaderImplementationPass::usesTexture(Tag textureTag) const
{
    if (m_pixelShader)
        return m_pixelShader->usesTexture(textureTag);
    if (!m_stage)    // the original dereferences the null vector (old PASS 0002/0003 data with a pixel shader); we answer false
        return false;
    for (size_t i = 0; i < m_stage->size(); ++i)
        if ((*m_stage)[i]->usesTexture(textureTag))
            return true;
    return false;
}

bool ShaderImplementationPass::usesTextureCoordinateSet(Tag tag) const
{
    if (m_vertexShader && m_vertexShader->usesTextureCoordinateSet(tag))
        return true;
    if (m_stage)
        for (size_t i = 0; i < m_stage->size(); ++i)
            if ((*m_stage)[i]->usesTextureCoordinateSet(tag))
                return true;
    return false;
}

// The part shared by PASS 0004..0009 after the DATA chunk: "PFFP" or "PVSH" transform unit, then the stages or a pixel shader.
void ShaderImplementationPass::loadTransformUnitAndStages(Iff &iff, int numberOfStages, bool ffpDefinesMaterial)
{
    // PASS 0004 (old pixel shader flag) is handled by its own loader; 0005..0009 use this. ffpDefinesMaterial: 0004/0005 take the material tag
    // from the FFP record (deprecated tag), 0006+ read it from the DATA chunk.
    const Tag unit = currentNameOrZero(iff);
    if (unit == TAG_PFFP)
    {
        m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, false);
        if (ffpDefinesMaterial)
            m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    }
    else if (unit == TAG_PVSH)
    {
        iff.enterForm(TAG_PVSH);
        ShaderHost::requireChunk(iff, TAG_0000, "PASS PVSH");
        const std::string name = iff.read_string();
        iff.exitChunk();
        iff.exitForm();
        m_vertexShader = VertexShader::fetch(name.c_str());
    }
    // else: retail DEBUG_FATAL("unknown transform unit") is compiled out; neither unit is created.

    if (numberOfStages == 0 && !iff.atEndOfForm() && iff.getCurrentName() == TAG_PPSH)
    {
        m_pixelShader = new PixelShader(iff);
    }
    else
    {
        m_stage = new Stages;
        m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
        for (int i = 0; i < numberOfStages; ++i)
            m_stage->push_back(new Stage(iff));
    }
}

void ShaderImplementationPass::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "PASS::load_0000");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0000");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, true);      // inline record
    m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.exitChunk();
    m_stage = new Stages;
    m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
    for (int i = 0; i < numberOfStages; ++i)
        m_stage->push_back(new Stage(iff));
    iff.exitForm();
}

void ShaderImplementationPass::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "PASS::load_0001");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0001");
    const int numberOfStages = iff.read_int8();
    iff.read_uint32();                                   // old pixel shader tag (retail ignores it)
    readEnum(iff, m_shadeMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, true);
    m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.exitChunk();
    m_stage = new Stages;
    m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
    for (int i = 0; i < numberOfStages; ++i)
        m_stage->push_back(new Stage(iff));
    iff.exitForm();
}

// PASS 0002 / 0003 share one layout (0003 adds a trailing unused vertex shader tag). The leading byte is the "old pixel shader" flag: when it
// is set the retail loader creates NO stages (m_stage stays null).
void ShaderImplementationPass::load_0002(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0002, "PASS::load_0002");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0002");
    const bool pixelShader = iff.read_uint8() != 0;
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, true);
    m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.exitChunk();
    if (!pixelShader)
    {
        m_stage = new Stages;
        m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
        for (int i = 0; i < numberOfStages; ++i)
            m_stage->push_back(new Stage(iff));
    }
    iff.exitForm();
}

void ShaderImplementationPass::load_0003(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0003, "PASS::load_0003");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0003");
    const bool pixelShader = iff.read_uint8() != 0;
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, true);
    m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.read_uint32();                                   // unused vertex shader tag
    iff.exitChunk();
    if (!pixelShader)
    {
        m_stage = new Stages;
        m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
        for (int i = 0; i < numberOfStages; ++i)
            m_stage->push_back(new Stage(iff));
    }
    iff.exitForm();
}

void ShaderImplementationPass::load_0004(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0004, "PASS::load_0004");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0004");
    const bool pixelShader = iff.read_uint8() != 0;
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.exitChunk();
    // transform unit, then (unless the old pixel shader flag is set) the stages
    const Tag unit = currentNameOrZero(iff);
    if (unit == TAG_PFFP)
    {
        m_fixedFunctionPipeline = new FixedFunctionPipeline(iff, false);
        m_materialTag = m_fixedFunctionPipeline->m_deprecated_lightingMaterialTag;
    }
    else if (unit == TAG_PVSH)
    {
        iff.enterForm(TAG_PVSH);
        ShaderHost::requireChunk(iff, TAG_0000, "PASS PVSH");
        const std::string name = iff.read_string();
        iff.exitChunk();
        iff.exitForm();
        m_vertexShader = VertexShader::fetch(name.c_str());
    }
    if (!pixelShader)
    {
        m_stage = new Stages;
        m_stage->reserve(static_cast<size_t>(numberOfStages > 0 ? numberOfStages : 0));
        for (int i = 0; i < numberOfStages; ++i)
            m_stage->push_back(new Stage(iff));
    }
    iff.exitForm();
}

void ShaderImplementationPass::load_0005(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0005, "PASS::load_0005");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0005");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    iff.exitChunk();
    loadTransformUnitAndStages(iff, numberOfStages, true);      // 0005: material tag still comes from the PFFP record
    iff.exitForm();
}

void ShaderImplementationPass::load_0006(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0006, "PASS::load_0006");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0006");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    m_materialTag = iff.read_uint32();
    iff.exitChunk();
    loadTransformUnitAndStages(iff, numberOfStages, false);
    iff.exitForm();
}

void ShaderImplementationPass::load_0007(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0007, "PASS::load_0007");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0007");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_textureFactorTag2 = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    m_materialTag = iff.read_uint32();
    iff.exitChunk();
    loadTransformUnitAndStages(iff, numberOfStages, false);
    iff.exitForm();
}

void ShaderImplementationPass::load_0008(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0008, "PASS::load_0008");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0008");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_textureFactorTag2 = iff.read_uint32();
    m_textureScrollTag = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    m_materialTag = iff.read_uint32();
    iff.exitChunk();
    loadTransformUnitAndStages(iff, numberOfStages, false);
    iff.exitForm();
}

void ShaderImplementationPass::load_0009(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0009, "PASS::load_0009");
    ShaderHost::requireChunk(iff, TAG_DATA, "PASS::load_0009");
    const int numberOfStages = iff.read_int8();
    readEnum(iff, m_shadeMode);
    readEnum(iff, m_fogMode);
    readBool(iff, m_ditherEnable);
    readBool(iff, m_zEnable);
    readBool(iff, m_zWrite);
    readEnum(iff, m_zCompare);
    readBool(iff, m_alphaBlendEnable);
    readEnum(iff, m_alphaBlendOperation);
    readEnum(iff, m_alphaBlendSource);
    readEnum(iff, m_alphaBlendDestination);
    readBool(iff, m_alphaTestEnable);
    m_alphaTestReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_alphaTestFunction);
    m_writeEnable = iff.read_uint8();
    m_textureFactorTag = iff.read_uint32();
    m_textureFactorTag2 = iff.read_uint32();
    m_textureScrollTag = iff.read_uint32();
    readBool(iff, m_stencilEnable);
    readBool(iff, m_stencilTwoSidedMode);
    m_stencilReferenceValueTag = iff.read_uint32();
    readEnum(iff, m_stencilCompareFunction);
    readEnum(iff, m_stencilPassOperation);
    readEnum(iff, m_stencilZFailOperation);
    readEnum(iff, m_stencilFailOperation);
    readEnum(iff, m_stencilCounterClockwiseCompareFunction);
    readEnum(iff, m_stencilCounterClockwisePassOperation);
    readEnum(iff, m_stencilCounterClockwiseZFailOperation);
    readEnum(iff, m_stencilCounterClockwiseFailOperation);
    m_stencilWriteMask = iff.read_uint32();
    m_stencilMask = iff.read_uint32();
    m_materialTag = iff.read_uint32();
    iff.exitChunk();
    loadTransformUnitAndStages(iff, numberOfStages, false);
    iff.exitForm();
}

// =================================================================================================================================
// ShaderImplementation
void ShaderImplementation::install() {}      // an empty function in the retail exe
void ShaderImplementation::remove() {}
int ShaderImplementation::unknownVersionCount() { return s_unknownVersions; }
int ShaderImplementation::liveCount() { return s_liveImplementations; }

ShaderImplementation::ShaderImplementation(const char *name, Iff &iff)
    : m_users(0), m_graphicsData(nullptr), m_name(nullptr), m_pass(new Passes), m_phase(-1), m_castsShadows(true), m_isCollidable(true)
{
    if (name)
    {
        const size_t length = std::strlen(name) + 1;
        m_name = new char[length];
        std::memcpy(m_name, name, length);
    }
    ++s_liveImplementations;
    load(iff);
}

ShaderImplementation::~ShaderImplementation()
{
    delete[] m_name;
    delete m_graphicsData;
    for (size_t i = 0; i < m_pass->size(); ++i)
        delete (*m_pass)[i];
    delete m_pass;
    --s_liveImplementations;
}

void ShaderImplementation::fetch() const
{
    ShaderImplementationList::enterCriticalSection();
    ++m_users;
    ShaderImplementationList::leaveCriticalSection();
}

void ShaderImplementation::release() const
{
    ShaderImplementationList::enterCriticalSection();
    if (--m_users <= 0)
    {
        ShaderImplementationList::remove(this);
        delete this;
    }
    ShaderImplementationList::leaveCriticalSection();
}

bool ShaderImplementation::isOpaqueSolid() const
{
    if (m_pass->empty())
        return false;
    const Pass *pass = (*m_pass)[0];
    return !pass->hasAlphaBlending() && !pass->hasAlphaTesting();
}

bool ShaderImplementation::usesVertexShader() const
{
    if (m_pass->empty())
        return false;
    return (*m_pass)[0]->usesVertexShader();
}

#define SHADER_IMPLEMENTATION_USES(name)                         \
    bool ShaderImplementation::name(Tag tag) const                \
    {                                                            \
        for (size_t i = 0; i < m_pass->size(); ++i)              \
            if ((*m_pass)[i]->name(tag))                         \
                return true;                                     \
        return false;                                            \
    }
SHADER_IMPLEMENTATION_USES(usesMaterial)
SHADER_IMPLEMENTATION_USES(usesTexture)
SHADER_IMPLEMENTATION_USES(usesTextureCoordinateSet)
SHADER_IMPLEMENTATION_USES(usesTextureFactor)
SHADER_IMPLEMENTATION_USES(usesTextureScroll)
SHADER_IMPLEMENTATION_USES(usesAlphaReference)
SHADER_IMPLEMENTATION_USES(usesStencilReference)
#undef SHADER_IMPLEMENTATION_USES

void ShaderImplementation::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_IMPL, "ShaderImplementation::load");
    switch (currentNameOrZero(iff))
    {
        case TAG_0000: load_0000(iff); break;
        case TAG_0001: load_0001(iff); break;
        case TAG_0002: load_0002(iff); break;
        case TAG_0003: load_0003(iff); break;
        case TAG_0004: load_0004(iff); break;
        case TAG_0005: load_0005(iff); break;
        case TAG_0006: load_0006(iff); break;
        case TAG_0007: load_0007(iff); break;
        default: noteUnknownVersion(); break;     // IMPL 0008/0009 (later builds) are not understood by this exe
    }
    iff.exitForm();
}

void ShaderImplementation::loadPasses(Iff &iff, int numberOfPasses)
{
    m_pass->reserve(static_cast<size_t>(numberOfPasses > 0 ? numberOfPasses : 0));
    for (int i = 0; i < numberOfPasses; ++i)
        m_pass->push_back(new Pass(iff));
}

void ShaderImplementation::checkOldVersionForSupport()
{
    const ShaderHost::Services &s = ShaderHost::services();
    if (!m_pass->empty())
    {
        if (usesVertexShader())
        {
            if (s.getShaderCapability() < 0x101)
                return;
        }
        else
        {
            if (s.getShaderCapability() > 0x100)
                return;
        }
    }
    m_graphicsData = s.createShaderImplementationGraphicsData(*this);
}

void ShaderImplementation::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "IMPL::load_0000");
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0000");
    const int numberOfPasses = iff.read_int8();
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    // infer the phase from the first pass' alpha blending state
    if (numberOfPasses && (*m_pass)[0]->hasAlphaBlending())
        m_phase = ShaderHost::services().getPhase(TAG_ALPH);
    else
        m_phase = ShaderHost::services().getPhase(TAG_MAIN);
    m_castsShadows = m_isCollidable = isOpaqueSolid();
    checkOldVersionForSupport();
}

void ShaderImplementation::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "IMPL::load_0001");
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0001");
    const int numberOfPasses = iff.read_int8();
    iff.read_uint8();                                 // ignored bool
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    if (numberOfPasses && (*m_pass)[0]->hasAlphaBlending())
        m_phase = ShaderHost::services().getPhase(TAG_ALPH);
    else
        m_phase = ShaderHost::services().getPhase(TAG_MAIN);
    m_castsShadows = m_isCollidable = isOpaqueSolid();
    checkOldVersionForSupport();
}

void ShaderImplementation::load_0002(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0002, "IMPL::load_0002");
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0002");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    m_castsShadows = m_isCollidable = isOpaqueSolid();
    checkOldVersionForSupport();
}

// OPTN: every option tag must be enabled in GraphicsOptionTags, else the implementation is rejected (returns false: caller exits the forms).
bool ShaderImplementation::optionTagsAllEnabled(Iff &iff)
{
    if (!iff.enterChunk(TAG_OPTN))
        return true;
    const int numberOfOptionTags = static_cast<int>(iff.getChunkLengthTotal() / 4);
    for (int i = 0; i < numberOfOptionTags; ++i)
    {
        if (!GraphicsOptionTags::get(iff.read_uint32()))
        {
            iff.exitChunk();
            return false;
        }
    }
    iff.exitChunk();
    return true;
}

// SCAP: does any stored capability (after `remap`) equal Graphics::getShaderCapability()?  (loop stops at the first match)
bool ShaderImplementation::readSupportedCapabilityChunk(Iff &iff, int (*remap)(int))
{
    const int graphicsShaderCapability = ShaderHost::services().getShaderCapability();
    bool supported = false;
    ShaderHost::requireChunk(iff, TAG_SCAP, "IMPL SCAP");
    while (!supported && iff.getChunkLengthLeft() / 4 != 0)
    {
        const int stored = iff.read_int32();
        if ((remap ? remap(stored) : stored) == graphicsShaderCapability)
            supported = true;
    }
    iff.exitChunk();
    return supported;
}

void ShaderImplementation::load_0003(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0003, "IMPL::load_0003");
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0003");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    iff.exitChunk();
    if (!optionTagsAllEnabled(iff))
    {
        iff.exitForm();
        return;
    }
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    m_castsShadows = m_isCollidable = isOpaqueSolid();
    checkOldVersionForSupport();
}

void ShaderImplementation::load_0004(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0004, "IMPL::load_0004");
    const bool supported = readSupportedCapabilityChunk(iff, remapOldInconsistentShaderCapabilityLevels);
    if (!supported && !ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability)
    {
        iff.exitForm();
        return;
    }
    if (!optionTagsAllEnabled(iff))
    {
        iff.exitForm();
        return;
    }
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0004");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    m_castsShadows = m_isCollidable = isOpaqueSolid();
    if (supported)
        m_graphicsData = ShaderHost::services().createShaderImplementationGraphicsData(*this);
}

void ShaderImplementation::load_0005(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0005, "IMPL::load_0005");
    const bool supported = readSupportedCapabilityChunk(iff, remapOldInconsistentShaderCapabilityLevels);
    if (!supported && !ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability)
    {
        iff.exitForm();
        return;
    }
    if (!optionTagsAllEnabled(iff))
    {
        iff.exitForm();
        return;
    }
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0005");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    m_castsShadows = iff.read_uint8() != 0;
    m_isCollidable = iff.read_uint8() != 0;
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    if (supported)
        m_graphicsData = ShaderHost::services().createShaderImplementationGraphicsData(*this);
}

void ShaderImplementation::load_0006(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0006, "IMPL::load_0006");
    const bool supported = readSupportedCapabilityChunk(iff, remapRecentInconsistentShaderCapabilityLevels);
    if (!supported && !ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability)
    {
        iff.exitForm();
        return;
    }
    if (!optionTagsAllEnabled(iff))
    {
        iff.exitForm();
        return;
    }
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0006");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    m_castsShadows = iff.read_uint8() != 0;
    m_isCollidable = iff.read_uint8() != 0;
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    if (supported)
        m_graphicsData = ShaderHost::services().createShaderImplementationGraphicsData(*this);
}

void ShaderImplementation::load_0007(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0007, "IMPL::load_0007");
    const bool supported = readSupportedCapabilityChunk(iff, nullptr);
    if (!supported && !ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability)
    {
        iff.exitForm();
        return;
    }
    if (!optionTagsAllEnabled(iff))
    {
        iff.exitForm();
        return;
    }
    ShaderHost::requireChunk(iff, TAG_DATA, "IMPL::load_0007");
    const int numberOfPasses = iff.read_int8();
    m_phase = ShaderHost::services().getPhase(iff.read_uint32());
    m_castsShadows = iff.read_uint8() != 0;
    m_isCollidable = iff.read_uint8() != 0;
    iff.exitChunk();
    loadPasses(iff, numberOfPasses);
    iff.exitForm();
    if (supported)
        m_graphicsData = ShaderHost::services().createShaderImplementationGraphicsData(*this);
}
