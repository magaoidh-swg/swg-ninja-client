// BlueprintTextureRendererTemplate.cpp
//
// Deviations from the retail code (each deliberate):
//   * Required FORMs / chunks that are missing are a Fatal here (ShaderHost::requireForm / requireChunk).  The retail Iff returns false silently and the loader
//     carries on reading whatever follows; no shipped .trt takes that path (the census test loads every one of them).
//   * An unsupported render command / camera / condition / operation / template version is a Fatal in retail too (same texts).  The retail texts for a render command
//     and a camera show Iff::formatLocation (file name and position) in the brackets; the empirical Iff has no file name, so the tag is shown (as the
//     retail condition / operation texts do, with unprintable bytes as '?').
//   * The deprecated condition 'CVTP' builds a TrueAlwaysCondition whose loader then expects a chunk 'TRUE' (reproduced, as retail): a CVTP chunk is a Fatal here, retail goes
//     on reading with the cursor still in front of the chunk.  No shipped file contains one.
//   * Index checks the retail code does not have (it indexes its vectors unchecked): a shader index or variable index outside its vector skips the operation /
//     render set with a Warning, getVertexBuffer / getIndexBuffer / fetchTexture with an index outside the vector are a Fatal.  Every index in a shipped .trt is in
//     range (the census test verifies this for all of them).
//   * The destination runtime formats of the DEST chunk are read and discarded: the retail loader converts the old format numbers through the table
//     and hands them to TextureRendererTemplate::setDestinationRuntimeFormats, which ignores its arguments and records the single format TF_ARGB_8888.
//   * The destructor releases the shared texture renderers from a snapshot of the map (a release that deletes a renderer erases its map entry through
//     notifySharedTextureDestruction, which invalidates the iterator the retail loop keeps using).
#include "BlueprintTextureRendererTemplate.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "BlueprintSharedTextureRenderer.h"
#include "BlueprintTextureRenderer.h"
#include "Colors.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "Shader.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Tag.h"
#include "TextureRendererList.h"
#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/Texture.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <limits>

namespace
{
    // tags of the BTRT form (docs: the chunk / form names are read from the data, the loader tests them by value)
    const Tag TAG_AND  = TAG_STR("AND ");
    const Tag TAG_BTRT = TAG_STR("BTRT");
    const Tag TAG_CAM  = TAG_STR("CAM ");
    const Tag TAG_CFBC = TAG_STR("CFBC");
    const Tag TAG_COND = TAG_STR("COND");
    const Tag TAG_CVTP = TAG_STR("CVTP");
    const Tag TAG_DEST = TAG_STR("DEST");
    const Tag TAG_FALS = TAG_STR("FALS");
    const Tag TAG_FOPS = TAG_STR("FOPS");
    const Tag TAG_IBS  = TAG_STR("IBS ");
    const Tag TAG_IDAT = TAG_STR("IDAT");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_NOP  = TAG_STR("NOP ");
    const Tag TAG_OR   = TAG_STR("OR  ");
    const Tag TAG_PCAM = TAG_STR("PCAM");
    const Tag TAG_PCMD = TAG_STR("PCMD");
    const Tag TAG_PCMS = TAG_STR("PCMS");
    const Tag TAG_RCMS = TAG_STR("RCMS");
    const Tag TAG_RTFC = TAG_STR("RTFC");
    const Tag TAG_RTLI = TAG_STR("RTLI");
    const Tag TAG_SHTM = TAG_STR("SHTM");
    const Tag TAG_SRSC = TAG_STR("SRSC");
    const Tag TAG_SST1 = TAG_STR("SST1");
    const Tag TAG_SST2 = TAG_STR("SST2");
    const Tag TAG_SSTC = TAG_STR("SSTC");
    const Tag TAG_STF  = TAG_STR("STF ");
    const Tag TAG_STFA = TAG_STR("STFA");
    const Tag TAG_STFP = TAG_STR("STFP");
    const Tag TAG_TOPS = TAG_STR("TOPS");
    const Tag TAG_TRUE = TAG_STR("TRUE");
    const Tag TAG_TXTS = TAG_STR("TXTS");
    const Tag TAG_UCAM = TAG_STR("UCAM");
    const Tag TAG_VBS  = TAG_STR("VBS ");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");

    std::string tagText(Tag tag)
    {
        char b[5];
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char c = static_cast<unsigned char>(tag >> (24 - 8 * i));
            b[i] = (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';       // isprint -> '?'
        }
        b[4] = 0;
        return b;
    }

    std::string fmt(const char *format, ...)
    {
        char buffer[1024];
        va_list ap;
        va_start(ap, format);
        std::vsnprintf(buffer, sizeof buffer, format, ap);
        va_end(ap);
        return buffer;
    }

    void req(Iff &iff, Tag form, const char *where) { ShaderHost::requireForm(iff, form, where); }
    void reqChunk(Iff &iff, Tag chunk, const char *where) { ShaderHost::requireChunk(iff, chunk, where); }

    template <class T> void deleteAll(std::vector<T *> *v)
    {
        if (!v)
            return;
        for (typename std::vector<T *>::iterator i = v->begin(); i != v->end(); ++i)
            delete *i;
        delete v;
    }

    // clamp as the retail code does it: below zero -> 0, else above the maximum -> the maximum
    int clampIndex(int value, int maximum)
    {
        if (value < 0)
            return 0;
        if (maximum < value)
            return maximum;
        return value;
    }

    // Texture::release / Texture::fetch / TextureList::fetch(const char *) of the textures the operations bind into shaders go through the ShaderHost seam, like the
    // textures of the shader system (the application binds the seam to TextureList / Texture, see ClientGraphicsSetup.cpp)
    void releaseTexture(const Texture *texture) { ShaderHost::services().textureRelease(texture); }

    bool shaderIndexOk(int index, const std::vector<Shader *> &shaders, const char *what)
    {
        if (index < 0 || index >= static_cast<int>(shaders.size()) || !shaders[static_cast<size_t>(index)])
        {
            Warning("BlueprintTextureRendererTemplate: %s shader index %d is outside the %d shaders, skipped", what, index, static_cast<int>(shaders.size()));
            return false;
        }
        return true;
    }
    bool valueIndexOk(int index, const std::vector<int> &intValues, const char *what)
    {
        if (index < 0 || index >= static_cast<int>(intValues.size()))
        {
            Warning("BlueprintTextureRendererTemplate: %s variable index %d is outside the %d values, skipped", what, index, static_cast<int>(intValues.size()));
            return false;
        }
        return true;
    }
}

// =================================================================================================================================
// embedded entity declarations
// =================================================================================================================================
namespace
{
    class Condition;
    class PrepareOperation;
    typedef BlueprintTextureRendererTemplate::IntVector    IntVector;
    typedef BlueprintTextureRendererTemplate::ShaderVector ShaderVector;
}

class BlueprintTextureRendererTemplate::PrepareCommand
{
public:
    PrepareCommand();
    ~PrepareCommand();
    void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate);
    void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const;
    void describe(std::string &out) const;

private:
    typedef std::vector<PrepareOperation *> PrepareOperationContainer;

    Condition                 *m_condition;          // +0
    PrepareOperationContainer *m_trueOperations;     // +4
    PrepareOperationContainer *m_falseOperations;    // +8

    PrepareCommand(const PrepareCommand &);
    PrepareCommand &operator=(const PrepareCommand &);
};

class BlueprintTextureRendererTemplate::RenderCommand
{
public:
    static RenderCommand *createRenderCommand_0001(Iff *iff);
    static RenderCommand *createRenderPrimitive_0001(Iff *iff);

    RenderCommand() {}
    virtual ~RenderCommand() {}
    virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const = 0;   // slot 1
    virtual void describe(std::string &out) const = 0;

private:
    RenderCommand(const RenderCommand &);
    RenderCommand &operator=(const RenderCommand &);
};

class BlueprintTextureRendererTemplate::CameraSetup
{
public:
    static CameraSetup *create_0001(Iff *iff);

    CameraSetup() {}
    virtual ~CameraSetup() {}
    virtual const Camera *getCamera(const Texture &destTexture, const IntVector &intValues, int mipmapLevel) const = 0;   // slot 1
    virtual void describe(std::string &out) const = 0;
};

class BlueprintTextureRendererTemplate::VariableFactory
{
public:
    virtual ~VariableFactory() {}
    virtual CustomizationVariable *createCustomizationVariable() const = 0;         // slot 1
    const std::string &getName() const { return m_name; }                            // +4
    bool               isPrivate() const { return m_isPrivate; }                     // +0x10
    virtual void       describe(std::string &out) const = 0;

protected:
    VariableFactory(const std::string &name, bool isPrivate) : m_name(name), m_isPrivate(isPrivate) {}

private:
    VariableFactory();
    VariableFactory(const VariableFactory &);
    VariableFactory &operator=(const VariableFactory &);

    std::string m_name;
    bool        m_isPrivate;
};

class BlueprintTextureRendererTemplate::BasicRangedIntVariableFactory : public BlueprintTextureRendererTemplate::VariableFactory
{
public:
    BasicRangedIntVariableFactory(const std::string &name, bool isPrivate, int minValueInclusive, int maxValueExclusive)
        : VariableFactory(name, isPrivate), m_minValueInclusive(minValueInclusive), m_maxValueExclusive(maxValueExclusive) {}
    virtual CustomizationVariable *createCustomizationVariable() const                 // the default value is the minimum
    {
        return new BasicRangedIntCustomizationVariable(m_minValueInclusive, m_minValueInclusive, m_maxValueExclusive);
    }
    virtual void describe(std::string &out) const
    {
        out = fmt("var int \"%s\" private=%d min=%d max=%d", getName().c_str(), isPrivate() ? 1 : 0, m_minValueInclusive, m_maxValueExclusive);
    }

private:
    int m_minValueInclusive;      // +0x14
    int m_maxValueExclusive;      // +0x18
};

class BlueprintTextureRendererTemplate::PaletteColorVariableFactory : public BlueprintTextureRendererTemplate::VariableFactory
{
public:
    PaletteColorVariableFactory(const std::string &name, bool isPrivate, const PaletteArgb *palette)
        : VariableFactory(name, isPrivate), m_palette(palette)
    {
        m_palette->fetch();
    }
    virtual ~PaletteColorVariableFactory() { m_palette->release(); }
    virtual CustomizationVariable *createCustomizationVariable() const
    {
        return new PaletteColorCustomizationVariable(m_palette, 0);
    }
    virtual void describe(std::string &out) const
    {
        out = fmt("var palette \"%s\" private=%d palette=%s entries=%d", getName().c_str(), isPrivate() ? 1 : 0, m_palette->getName().getString(), m_palette->getEntryCount());
    }

private:
    const PaletteArgb *const m_palette;   // +0x14
};

namespace
{
    // =============================================================================================================================
    // BlueprintTextureRendererCamera (vtable: Camera with an empty drawScene; object 0x1f8)
    // =============================================================================================================================
    bool ms_installed = false;

    class BlueprintTextureRendererCamera : public Camera
    {
    public:
        BlueprintTextureRendererCamera() : Camera() {}
        void callBeginScene() const { beginScene(); }                              // virtual slot 23
        void callEndScene() const { endScene(); }                                  // virtual slot 25

    protected:
        virtual void drawScene() const {}
    };

    BlueprintTextureRendererCamera *ms_camera = nullptr;

    // =============================================================================================================================
    // render commands
    // =============================================================================================================================
    class ClearFrameBufferRenderCommand : public BlueprintTextureRendererTemplate::RenderCommand
    {
    public:
        ClearFrameBufferRenderCommand()
            : m_clearColor(true), m_colorValue(PackedArgb::solidBlack.getArgb()), m_clearDepth(true), m_depthValue(1.0f), m_clearStencil(true), m_stencilValue(0) {}
        virtual void execute(const BlueprintTextureRendererTemplate &, const IntVector &, ShaderVector &) const
        {
            Graphics::clearViewport(m_clearColor, m_colorValue, m_clearDepth, m_depthValue, m_clearStencil, m_stencilValue);
        }
        void load_0001(Iff *iff)
        {
            reqChunk(*iff, TAG_CFBC, "ClearFrameBufferRenderCommand::load_0001");
            m_clearColor = iff->read_int32() != 0;
            m_colorValue = iff->read_uint32();
            m_clearDepth = iff->read_int32() != 0;
            m_depthValue = iff->read_float();
            m_clearStencil = iff->read_int32() != 0;
            m_stencilValue = iff->read_uint32();
            iff->exitChunk();
        }
        virtual void describe(std::string &out) const
        {
            uint32_t depthBits;
            std::memcpy(&depthBits, &m_depthValue, 4);
            out = fmt("CFBC color=%d/%08x depth=%d/%08x stencil=%d/%08x", m_clearColor ? 1 : 0, m_colorValue, m_clearDepth ? 1 : 0, depthBits, m_clearStencil ? 1 : 0, m_stencilValue);
        }

    private:
        bool     m_clearColor;      // +4
        uint32_t m_colorValue;      // +8
        bool     m_clearDepth;      // +0xc
        float    m_depthValue;      // +0x10
        bool     m_clearStencil;    // +0x14
        uint32_t m_stencilValue;    // +0x18
    };

    class ShaderRenderSetCommand : public BlueprintTextureRendererTemplate::RenderCommand
    {
    public:
        ShaderRenderSetCommand() : m_shaderIndex(0) {}
        virtual ~ShaderRenderSetCommand()
        {
            for (std::vector<RenderCommand *>::iterator i = m_renderCommands.begin(); i != m_renderCommands.end(); ++i)
                delete *i;
        }
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "ShaderRenderSetCommand"))
                return;
            const StaticShader &shader = shaders[static_cast<size_t>(m_shaderIndex)]->prepareToView();      // Shader slot 5
            const int passCount = shader.getNumberOfPasses();
            for (int pass = 0; pass < passCount; ++pass)
            {
                Graphics::setStaticShader(shader, pass);
                for (std::vector<RenderCommand *>::const_iterator i = m_renderCommands.begin(); i != m_renderCommands.end(); ++i)
                    (*i)->execute(trTemplate, intValues, shaders);
            }
        }
        void load_0001(Iff *iff)
        {
            req(*iff, TAG_SRSC, "ShaderRenderSetCommand::load_0001");
            reqChunk(*iff, TAG_INFO, "ShaderRenderSetCommand::load_0001");
            m_shaderIndex = iff->read_int32();
            const int renderCommandCount = iff->read_int32();
            if (renderCommandCount > 0)
                m_renderCommands.reserve(static_cast<size_t>(renderCommandCount));
            iff->exitChunk();
            for (int i = 0; i < renderCommandCount; ++i)
                m_renderCommands.push_back(RenderCommand::createRenderPrimitive_0001(iff));
            iff->exitForm();
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("SRSC shader=%d {", m_shaderIndex);
            for (size_t i = 0; i < m_renderCommands.size(); ++i)
            {
                std::string sub;
                m_renderCommands[i]->describe(sub);
                out += (i ? "; " : " ") + sub;
            }
            out += " }";
        }

    private:
        int                         m_shaderIndex;       // +4
        std::vector<RenderCommand *> m_renderCommands;    // +8 (begin, end, cap)
    };

    class TriListIndexedRenderCommand : public BlueprintTextureRendererTemplate::RenderCommand
    {
    public:
        TriListIndexedRenderCommand()
            : m_vertexBufferIndex(0), m_indexBufferIndex(0), m_vertexBufferMinimumIndex(0), m_vertexBufferNumberOfVertices(0), m_indexBufferStartIndex(0), m_primitiveCount(0) {}
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &, ShaderVector &) const
        {
            const StaticVertexBuffer &vb = trTemplate.getVertexBuffer(m_vertexBufferIndex);
            const StaticIndexBuffer  &ib = trTemplate.getIndexBuffer(m_indexBufferIndex);
            Graphics::setVertexBuffer(vb);
            Graphics::setIndexBuffer(ib);
            Graphics::drawIndexedTriangleList(0, m_vertexBufferMinimumIndex, m_vertexBufferNumberOfVertices, m_indexBufferStartIndex, m_primitiveCount);
        }
        void load_0001(Iff *iff)
        {
            reqChunk(*iff, TAG_RTLI, "TriListIndexedRenderCommand::load_0001");
            m_vertexBufferIndex = iff->read_int32();
            m_indexBufferIndex = iff->read_int32();
            m_vertexBufferMinimumIndex = iff->read_int32();
            m_vertexBufferNumberOfVertices = iff->read_int32();
            m_indexBufferStartIndex = iff->read_int32();
            m_primitiveCount = iff->read_int32();
            iff->exitChunk();
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("RTLI vb=%d ib=%d min=%d n=%d start=%d prim=%d", m_vertexBufferIndex, m_indexBufferIndex, m_vertexBufferMinimumIndex, m_vertexBufferNumberOfVertices,
                      m_indexBufferStartIndex, m_primitiveCount);
        }

    private:
        int m_vertexBufferIndex;             // +4
        int m_indexBufferIndex;              // +8
        int m_vertexBufferMinimumIndex;      // +0xc
        int m_vertexBufferNumberOfVertices;  // +0x10
        int m_indexBufferStartIndex;         // +0x14
        int m_primitiveCount;                // +0x18
    };

    class TriFanRenderCommand : public BlueprintTextureRendererTemplate::RenderCommand
    {
    public:
        TriFanRenderCommand() : m_vertexBufferIndex(0) {}
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &, ShaderVector &) const
        {
            const StaticVertexBuffer &vb = trTemplate.getVertexBuffer(m_vertexBufferIndex);
            Graphics::setVertexBuffer(vb);
            Graphics::drawTriangleFan();
        }
        void load_0001(Iff *iff)
        {
            reqChunk(*iff, TAG_RTFC, "TriFanRenderCommand::load_0001");
            m_vertexBufferIndex = iff->read_int32();
            iff->exitChunk();
        }
        virtual void describe(std::string &out) const { out = fmt("RTFC vb=%d", m_vertexBufferIndex); }

    private:
        int m_vertexBufferIndex;             // +4
    };

    // =============================================================================================================================
    // prepare conditions
    // =============================================================================================================================
    class Condition
    {
    public:
        static Condition *create_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate);

        Condition() {}
        virtual ~Condition() {}
        virtual bool evaluate(const IntVector &intValues) const = 0;               // slot 1
        virtual void describe(std::string &out) const = 0;
    };

    class TrueAlwaysCondition : public Condition
    {
    public:
        TrueAlwaysCondition() {}
        void load_0001(Iff *iff) const
        {
            reqChunk(*iff, TAG_TRUE, "TrueAlwaysCondition::load_0001");
            iff->exitChunk();
        }
        virtual bool evaluate(const IntVector &) const { return true; }            // region
        virtual void describe(std::string &out) const { out = "TRUE"; }
    };

    class FalseAlwaysCondition : public Condition
    {
    public:
        FalseAlwaysCondition() {}
        void load_0001(Iff *iff) const
        {
            reqChunk(*iff, TAG_FALS, "FalseAlwaysCondition::load_0001");
            iff->exitChunk();
        }
        virtual bool evaluate(const IntVector &) const { return false; }
        virtual void describe(std::string &out) const { out = "FALS"; }
    };

    class OrCondition : public Condition
    {
    public:
        OrCondition() {}
        virtual ~OrCondition()
        {
            for (std::vector<Condition *>::iterator i = m_conditions.begin(); i != m_conditions.end(); ++i)
                delete *i;
        }
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            req(*iff, TAG_OR, "OrCondition::load_0001");
            reqChunk(*iff, TAG_INFO, "OrCondition::load_0001");
            const uint32_t conditionCount = iff->read_uint32();
            iff->exitChunk();
            if (conditionCount <= 0x100000u)
                m_conditions.reserve(conditionCount);
            for (uint32_t i = 0; i < conditionCount; ++i)
                m_conditions.push_back(Condition::create_0001(iff, trTemplate));
            iff->exitForm();
        }
        virtual bool evaluate(const IntVector &intValues) const
        {
            for (std::vector<Condition *>::const_iterator i = m_conditions.begin(); i != m_conditions.end(); ++i)
                if ((*i)->evaluate(intValues))
                    return true;
            return false;
        }
        virtual void describe(std::string &out) const { describeList("OR", m_conditions, out); }
        static void describeList(const char *name, const std::vector<Condition *> &conditions, std::string &out)
        {
            out = std::string(name) + "(";
            for (size_t i = 0; i < conditions.size(); ++i)
            {
                std::string sub;
                conditions[i]->describe(sub);
                out += (i ? "," : "") + sub;
            }
            out += ")";
        }

    private:
        std::vector<Condition *> m_conditions;     // +4 (begin, end, cap)
    };

    class AndCondition : public Condition
    {
    public:
        AndCondition() {}
        virtual ~AndCondition()
        {
            for (std::vector<Condition *>::iterator i = m_conditions.begin(); i != m_conditions.end(); ++i)
                delete *i;
        }
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            req(*iff, TAG_AND, "AndCondition::load_0001");
            reqChunk(*iff, TAG_INFO, "AndCondition::load_0001");
            const uint32_t conditionCount = iff->read_uint32();
            iff->exitChunk();
            if (conditionCount <= 0x100000u)
                m_conditions.reserve(conditionCount);
            for (uint32_t i = 0; i < conditionCount; ++i)
                m_conditions.push_back(Condition::create_0001(iff, trTemplate));
            iff->exitForm();
        }
        virtual bool evaluate(const IntVector &intValues) const
        {
            for (std::vector<Condition *>::const_iterator i = m_conditions.begin(); i != m_conditions.end(); ++i)
                if (!(*i)->evaluate(intValues))
                    return false;
            return true;
        }
        virtual void describe(std::string &out) const { OrCondition::describeList("AND", m_conditions, out); }

    private:
        std::vector<Condition *> m_conditions;     // +4
    };

    Condition *Condition::create_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
    {
        switch (iff->getCurrentName())
        {
            case TAG_TRUE:
            {
                TrueAlwaysCondition *const condition = new TrueAlwaysCondition;
                condition->load_0001(iff);
                return condition;
            }
            case TAG_FALS:
            {
                FalseAlwaysCondition *const condition = new FalseAlwaysCondition;
                condition->load_0001(iff);
                return condition;
            }
            case TAG_CVTP:
            {
                // deprecated: always a TrueAlwaysCondition whose loader then expects a TRUE chunk (enters TRUE, not CVTP)
                TrueAlwaysCondition *const condition = new TrueAlwaysCondition;
                condition->load_0001(iff);
                return condition;
            }
            case TAG_OR:
            {
                OrCondition *const condition = new OrCondition;
                condition->load_0001(iff, trTemplate);
                return condition;
            }
            case TAG_AND:
            {
                AndCondition *const condition = new AndCondition;
                condition->load_0001(iff, trTemplate);
                return condition;
            }
            default:
                Fatal("unsupported condition type [%s]", tagText(iff->getCurrentName()).c_str());
                return nullptr;
        }
    }

    // =============================================================================================================================
    // prepare operations
    // =============================================================================================================================
    class PrepareOperation
    {
    public:
        static PrepareOperation *create_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate);

        PrepareOperation() {}
        virtual ~PrepareOperation() {}
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const = 0;   // slot 1
        virtual void describe(std::string &out) const = 0;
    };

    class NoOperation : public PrepareOperation
    {
    public:
        NoOperation() {}
        void load_0001(Iff *iff) const
        {
            reqChunk(*iff, TAG_NOP, "NoOperation::load_0001");
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &, const IntVector &, ShaderVector &) const {}   // vtable: slot 1 is a bare ret
        virtual void describe(std::string &out) const { out = "NOP"; }
    };

    class SetShaderConstantTextureOperation : public PrepareOperation
    {
    public:
        SetShaderConstantTextureOperation() : m_shaderIndex(-1), m_textureTag(TAG_NONE), m_textureIndex(-1) {}
        void load_0001(Iff *iff)
        {
            reqChunk(*iff, TAG_SSTC, "SetShaderConstantTextureOperation::load_0001");
            m_shaderIndex = iff->read_int32();
            m_textureTag = iff->read_uint32();
            m_textureIndex = iff->read_int32();
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderConstantTextureOperation"))
                return;
            StaticShader *const shader = static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)]);
            const Texture *const texture = trTemplate.fetchTexture(m_textureIndex);
            shader->setTexture(m_textureTag, *texture);
            releaseTexture(texture);                                                       // Texture::release
        }
        virtual void describe(std::string &out) const { out = fmt("SSTC shader=%d tag=%08x tex=%d", m_shaderIndex, m_textureTag, m_textureIndex); }

    private:
        int m_shaderIndex;    // +4
        Tag m_textureTag;     // +8
        int m_textureIndex;   // +0xc
    };

    class SetShaderTexture1dOperation : public PrepareOperation
    {
    public:
        SetShaderTexture1dOperation()
            : m_shaderIndex(-1), m_textureTag(TAG_NONE), m_baseTextureIndex(-1), m_textureIndexVariableId(-1), m_entryCountSubscript0(-1) {}
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            reqChunk(*iff, TAG_SST1, "SetShaderTexture1dOperation::load_0001");
            m_shaderIndex = iff->read_int32();
            m_textureTag = iff->read_uint32();
            m_baseTextureIndex = iff->read_int32();
            const std::string name = iff->read_string();
            m_entryCountSubscript0 = iff->read_int32();
            m_textureIndexVariableId = trTemplate.submitRangedIntVariable(name, 0, m_entryCountSubscript0, true);
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderTexture1dOperation") || !valueIndexOk(m_textureIndexVariableId, intValues, "SetShaderTexture1dOperation"))
                return;
            StaticShader *const shader = static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)]);
            const int variableIndex = clampIndex(intValues[static_cast<size_t>(m_textureIndexVariableId)], m_entryCountSubscript0 - 1);
            const Texture *const texture = trTemplate.fetchTexture(m_baseTextureIndex + variableIndex);
            shader->setTexture(m_textureTag, *texture);
            releaseTexture(texture);
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("SST1 shader=%d tag=%08x base=%d var=%d n=%d", m_shaderIndex, m_textureTag, m_baseTextureIndex, m_textureIndexVariableId, m_entryCountSubscript0);
        }

    private:
        int m_shaderIndex;               // +4
        Tag m_textureTag;                // +8
        int m_baseTextureIndex;          // +0xc
        int m_textureIndexVariableId;    // +0x10
        int m_entryCountSubscript0;      // +0x14
    };

    class SetShaderTexture2dOperation : public PrepareOperation
    {
    public:
        SetShaderTexture2dOperation()
            : m_shaderIndex(-1), m_textureTag(TAG_NONE), m_baseTextureIndex(-1), m_subscript0VariableId(-1), m_entryCountSubscript0(-1), m_subscript1VariableId(-1), m_entryCountSubscript1(-1) {}
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            reqChunk(*iff, TAG_SST2, "SetShaderTexture2dOperation::load_0001");
            m_shaderIndex = iff->read_int32();
            m_textureTag = iff->read_uint32();
            m_baseTextureIndex = iff->read_int32();
            std::string name = iff->read_string();                                    // char[1024]
            m_entryCountSubscript0 = iff->read_int32();
            m_subscript0VariableId = trTemplate.submitRangedIntVariable(name, 0, m_entryCountSubscript0, true);
            name = iff->read_string();
            m_entryCountSubscript1 = iff->read_int32();
            m_subscript1VariableId = trTemplate.submitRangedIntVariable(name, 0, m_entryCountSubscript1, true);
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderTexture2dOperation") || !valueIndexOk(m_subscript0VariableId, intValues, "SetShaderTexture2dOperation") ||
                !valueIndexOk(m_subscript1VariableId, intValues, "SetShaderTexture2dOperation"))
                return;
            StaticShader *const shader = static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)]);
            const int subscript0 = clampIndex(intValues[static_cast<size_t>(m_subscript0VariableId)], m_entryCountSubscript0 - 1);
            const int subscript1 = clampIndex(intValues[static_cast<size_t>(m_subscript1VariableId)], m_entryCountSubscript1 - 1);
            const Texture *const texture = trTemplate.fetchTexture(m_entryCountSubscript1 * subscript0 + m_baseTextureIndex + subscript1);
            shader->setTexture(m_textureTag, *texture);
            releaseTexture(texture);
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("SST2 shader=%d tag=%08x base=%d v0=%d n0=%d v1=%d n1=%d", m_shaderIndex, m_textureTag, m_baseTextureIndex, m_subscript0VariableId, m_entryCountSubscript0,
                      m_subscript1VariableId, m_entryCountSubscript1);
        }

    private:
        int m_shaderIndex;            // +4
        Tag m_textureTag;             // +8
        int m_baseTextureIndex;       // +0xc
        int m_subscript0VariableId;   // +0x10
        int m_entryCountSubscript0;   // +0x14
        int m_subscript1VariableId;   // +0x18
        int m_entryCountSubscript1;   // +0x1c
    };

    class SetShaderTextureFactorOperation : public PrepareOperation
    {
    public:
        SetShaderTextureFactorOperation() : m_shaderIndex(-1), m_textureFactorTag(TAG_NONE), m_textureFactorVariableId(-1) {}
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            reqChunk(*iff, TAG_STF, "SetShaderTextureFactorOperation::load_0001");
            m_shaderIndex = iff->read_int32();
            m_textureFactorTag = iff->read_uint32();
            const std::string name = iff->read_string();
            m_textureFactorVariableId = trTemplate.submitRangedIntVariable(name, (std::numeric_limits<int>::min)(), (std::numeric_limits<int>::max)(), true);   // 0x80000000 .. 0x7fffffff
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderTextureFactorOperation") || !valueIndexOk(m_textureFactorVariableId, intValues, "SetShaderTextureFactorOperation"))
                return;
            static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)])->setTextureFactor(m_textureFactorTag, static_cast<uint32_t>(intValues[static_cast<size_t>(m_textureFactorVariableId)]));
        }
        virtual void describe(std::string &out) const { out = fmt("STF shader=%d tag=%08x var=%d", m_shaderIndex, m_textureFactorTag, m_textureFactorVariableId); }

    private:
        int m_shaderIndex;                 // +4
        Tag m_textureFactorTag;            // +8
        int m_textureFactorVariableId;     // +0xc
    };

    class SetShaderTextureFactorAlphaOperation : public PrepareOperation
    {
    public:
        SetShaderTextureFactorAlphaOperation() : m_shaderIndex(-1), m_textureFactorTag(TAG_NONE), m_alphaVariableId(-1), m_constantColor(0u) {}
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            reqChunk(*iff, TAG_STFA, "SetShaderTextureFactorAlphaOperation::load_0001");
            m_shaderIndex = iff->read_int32();
            m_textureFactorTag = iff->read_uint32();
            m_constantColor.setR(iff->read_uint8());
            m_constantColor.setG(iff->read_uint8());
            m_constantColor.setB(iff->read_uint8());
            const std::string name = iff->read_string();
            m_alphaVariableId = trTemplate.submitRangedIntVariable(name, 0, 0x100, true);
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderTextureFactorAlphaOperation") || !valueIndexOk(m_alphaVariableId, intValues, "SetShaderTextureFactorAlphaOperation"))
                return;
            const uint32_t textureFactor = (static_cast<uint32_t>(static_cast<uint8_t>(intValues[static_cast<size_t>(m_alphaVariableId)])) << 24) | (m_constantColor.getArgb() & 0x00ffffffu);
            static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)])->setTextureFactor(m_textureFactorTag, textureFactor);
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("STFA shader=%d tag=%08x var=%d color=%06x", m_shaderIndex, m_textureFactorTag, m_alphaVariableId, m_constantColor.getArgb() & 0x00ffffffu);
        }

    private:
        int        m_shaderIndex;          // +4
        Tag        m_textureFactorTag;     // +8
        int        m_alphaVariableId;      // +0xc
        PackedArgb m_constantColor;        // +0x10
    };

    class SetShaderTextureFactorFromPaletteOperation : public PrepareOperation
    {
    public:
        SetShaderTextureFactorFromPaletteOperation() : m_shaderIndex(-1), m_textureFactorNameTag(TAG_NONE), m_palette(nullptr), m_variableIndex(-1) {}
        virtual ~SetShaderTextureFactorFromPaletteOperation()
        {
            if (m_palette)
            {
                m_palette->release();
                m_palette = nullptr;
            }
        }
        void load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
        {
            reqChunk(*iff, TAG_STFP, "SetShaderTextureFactorFromPaletteOperation::load_0001");
            m_shaderIndex = iff->read_int16();
            m_textureFactorNameTag = iff->read_uint32();
            const std::string palettePath = iff->read_string();                       // char[1040]
            m_palette = PaletteArgbList::fetch(TemporaryCrcString(palettePath.c_str(), true));
            const std::string variableName = iff->read_string();
            const bool variableIsPrivate = iff->read_int8() != 0;
            m_variableIndex = trTemplate.submitPaletteColorVariable(variableName, palettePath.c_str(), variableIsPrivate);
            iff->exitChunk();
        }
        virtual void execute(const BlueprintTextureRendererTemplate &, const IntVector &intValues, ShaderVector &shaders) const
        {
            if (!shaderIndexOk(m_shaderIndex, shaders, "SetShaderTextureFactorFromPaletteOperation") || !valueIndexOk(m_variableIndex, intValues, "SetShaderTextureFactorFromPaletteOperation"))
                return;
            int paletteEntryIndex = intValues[static_cast<size_t>(m_variableIndex)];
            const int paletteEntryCount = m_palette->getEntryCount();
            if (paletteEntryIndex < 0 || paletteEntryCount <= paletteEntryIndex)
                paletteEntryIndex = paletteEntryCount - 1;
            const PackedArgb &color = m_palette->getEntry(paletteEntryIndex);
            static_cast<StaticShader *>(shaders[static_cast<size_t>(m_shaderIndex)])->setTextureFactor(m_textureFactorNameTag, color.getArgb());
        }
        virtual void describe(std::string &out) const
        {
            out = fmt("STFP shader=%d tag=%08x palette=%s var=%d", m_shaderIndex, m_textureFactorNameTag, m_palette ? m_palette->getName().getString() : "-", m_variableIndex);
        }

    private:
        int                m_shaderIndex;            // +4
        Tag                m_textureFactorNameTag;   // +8
        const PaletteArgb *m_palette;                // +0xc
        int                m_variableIndex;          // +0x10
    };

    PrepareOperation *PrepareOperation::create_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
    {
        switch (iff->getCurrentName())
        {
            case TAG_NOP:
            {
                NoOperation *const operation = new NoOperation;
                operation->load_0001(iff);
                return operation;
            }
            case TAG_SSTC:
            {
                SetShaderConstantTextureOperation *const operation = new SetShaderConstantTextureOperation;
                operation->load_0001(iff);
                return operation;
            }
            case TAG_SST1:
            {
                SetShaderTexture1dOperation *const operation = new SetShaderTexture1dOperation;
                operation->load_0001(iff, trTemplate);
                return operation;
            }
            case TAG_SST2:
            {
                SetShaderTexture2dOperation *const operation = new SetShaderTexture2dOperation;
                operation->load_0001(iff, trTemplate);
                return operation;
            }
            case TAG_STF:
            {
                SetShaderTextureFactorOperation *const operation = new SetShaderTextureFactorOperation;
                operation->load_0001(iff, trTemplate);
                return operation;
            }
            case TAG_STFA:
            {
                SetShaderTextureFactorAlphaOperation *const operation = new SetShaderTextureFactorAlphaOperation;
                operation->load_0001(iff, trTemplate);
                return operation;
            }
            case TAG_STFP:
            {
                SetShaderTextureFactorFromPaletteOperation *const operation = new SetShaderTextureFactorFromPaletteOperation;
                operation->load_0001(iff, trTemplate);
                return operation;
            }
            default:
                Fatal("unsupported operation type [%s]", tagText(iff->getCurrentName()).c_str());
                return nullptr;
        }
    }

    // =============================================================================================================================
    // camera setup
    // =============================================================================================================================
    class ParallelProjectionCameraSetup : public BlueprintTextureRendererTemplate::CameraSetup
    {
    public:
        ParallelProjectionCameraSetup() : m_normalizedLength(1.0f) {}
        virtual const Camera *getCamera(const Texture &destTexture, const IntVector &, int mipmapLevel) const
        {
            const unsigned level = static_cast<unsigned>(mipmapLevel) & 0x1f;
            const int viewportWidth = (std::max)(1, static_cast<int>(static_cast<unsigned>(destTexture.getWidth()) >> level));
            const int viewportHeight = (std::max)(1, static_cast<int>(static_cast<unsigned>(destTexture.getHeight()) >> level));
            ms_camera->setViewport(0, 0, viewportWidth, viewportHeight);
            ms_camera->setParallelProjection(0.0f, 0.0f, m_normalizedLength, m_normalizedLength);
            return ms_camera;
        }
        void load_0001(Iff *iff)
        {
            reqChunk(*iff, TAG_PCAM, "ParallelProjectionCameraSetup::load_0001");
            m_normalizedLength = iff->read_float();
            iff->exitChunk();
        }
        virtual void describe(std::string &out) const
        {
            uint32_t bits;
            std::memcpy(&bits, &m_normalizedLength, 4);
            out = fmt("PCAM length=%08x", bits);
        }

    private:
        float m_normalizedLength;   // +4
    };
}

// =================================================================================================================================
// RenderCommand / PrepareCommand / CameraSetup
// =================================================================================================================================
BlueprintTextureRendererTemplate::RenderCommand *BlueprintTextureRendererTemplate::RenderCommand::createRenderCommand_0001(Iff *iff)
{
    switch (iff->getCurrentName())
    {
        case TAG_CFBC:
        {
            ClearFrameBufferRenderCommand *const renderCommand = new ClearFrameBufferRenderCommand;
            renderCommand->load_0001(iff);
            return renderCommand;
        }
        case TAG_SRSC:
        {
            ShaderRenderSetCommand *const renderCommand = new ShaderRenderSetCommand;
            renderCommand->load_0001(iff);
            return renderCommand;
        }
        default:
            Fatal("unsupported BlueprintTextureRenderer render command [%s]", tagText(iff->getCurrentName()).c_str());
            return nullptr;
    }
}

BlueprintTextureRendererTemplate::RenderCommand *BlueprintTextureRendererTemplate::RenderCommand::createRenderPrimitive_0001(Iff *iff)
{
    switch (iff->getCurrentName())
    {
        case TAG_RTFC:
        {
            TriFanRenderCommand *const renderCommand = new TriFanRenderCommand;
            renderCommand->load_0001(iff);
            return renderCommand;
        }
        case TAG_RTLI:
        {
            TriListIndexedRenderCommand *const renderCommand = new TriListIndexedRenderCommand;
            renderCommand->load_0001(iff);
            return renderCommand;
        }
        default:
            Fatal("unsupported BlueprintTextureRenderer render command [%s]", tagText(iff->getCurrentName()).c_str());
            return nullptr;
    }
}

BlueprintTextureRendererTemplate::PrepareCommand::PrepareCommand() : m_condition(nullptr), m_trueOperations(nullptr), m_falseOperations(nullptr) {}

BlueprintTextureRendererTemplate::PrepareCommand::~PrepareCommand()
{
    delete m_condition;
    deleteAll(m_trueOperations);
    deleteAll(m_falseOperations);
}

void BlueprintTextureRendererTemplate::PrepareCommand::load_0001(Iff *iff, BlueprintTextureRendererTemplate &trTemplate)
{
    req(*iff, TAG_PCMD, "PrepareCommand::load_0001");

    // the condition is optional: without one the true operations always run
    if (iff->enterForm(TAG_COND))
    {
        m_condition = Condition::create_0001(iff, trTemplate);
        iff->exitForm();
    }

    if (iff->enterForm(TAG_TOPS))                                                  // true operations (optional)
    {
        reqChunk(*iff, TAG_INFO, "PrepareCommand::load_0001");
        const uint32_t operationCount = iff->read_uint32();
        iff->exitChunk();
        m_trueOperations = new PrepareOperationContainer;
        if (operationCount <= 0x100000u)
            m_trueOperations->reserve(operationCount);
        for (uint32_t i = 0; i < operationCount; ++i)
            m_trueOperations->push_back(PrepareOperation::create_0001(iff, trTemplate));
        iff->exitForm();
    }

    if (iff->enterForm(TAG_FOPS))                                                  // false operations (optional)
    {
        reqChunk(*iff, TAG_INFO, "PrepareCommand::load_0001");
        const uint32_t operationCount = iff->read_uint32();
        iff->exitChunk();
        m_falseOperations = new PrepareOperationContainer;
        if (operationCount <= 0x100000u)
            m_falseOperations->reserve(operationCount);
        for (uint32_t i = 0; i < operationCount; ++i)
            m_falseOperations->push_back(PrepareOperation::create_0001(iff, trTemplate));
        iff->exitForm();
    }

    iff->exitForm();
}

void BlueprintTextureRendererTemplate::PrepareCommand::execute(const BlueprintTextureRendererTemplate &trTemplate, const IntVector &intValues, ShaderVector &shaders) const
{
    if (!m_condition || m_condition->evaluate(intValues))
    {
        if (m_trueOperations)
            for (PrepareOperationContainer::const_iterator i = m_trueOperations->begin(); i != m_trueOperations->end(); ++i)
                (*i)->execute(trTemplate, intValues, shaders);
    }
    else if (m_falseOperations)
    {
        for (PrepareOperationContainer::const_iterator i = m_falseOperations->begin(); i != m_falseOperations->end(); ++i)
            (*i)->execute(trTemplate, intValues, shaders);
    }
}

void BlueprintTextureRendererTemplate::PrepareCommand::describe(std::string &out) const
{
    out = "PCMD cond=";
    if (m_condition)
    {
        std::string c;
        m_condition->describe(c);
        out += c;
    }
    else
        out += "-";
    const PrepareOperationContainer *const lists[2] = { m_trueOperations, m_falseOperations };
    const char *const names[2] = { " true={", " false={" };
    for (int l = 0; l < 2; ++l)
    {
        out += names[l];
        if (lists[l])
            for (size_t i = 0; i < lists[l]->size(); ++i)
            {
                std::string o;
                (*lists[l])[i]->describe(o);
                out += (i ? "; " : " ") + o;
            }
        out += lists[l] ? " }" : "}";
    }
}

BlueprintTextureRendererTemplate::CameraSetup *BlueprintTextureRendererTemplate::CameraSetup::create_0001(Iff *iff)
{
    switch (iff->getCurrentName())
    {
        case TAG_PCAM:
        {
            ParallelProjectionCameraSetup *const cameraSetup = new ParallelProjectionCameraSetup;
            cameraSetup->load_0001(iff);
            return cameraSetup;
        }
        case TAG_UCAM:
            Fatal("add support");
            return nullptr;
        default:
            Fatal("unsupported BlueprintTextureRendererTemplate camera [%s]", tagText(iff->getCurrentName()).c_str());
            return nullptr;
    }
}

// =================================================================================================================================
// BlueprintTextureRendererTemplate
// =================================================================================================================================

void BlueprintTextureRendererTemplate::install()
{
    ExitChain::add(&BlueprintTextureRendererTemplate::remove, "BlueprintTextureRendererTemplate", 0, false);
    ms_camera = new BlueprintTextureRendererCamera;
    TextureRendererList::registerTemplateLoader(TAG_BTRT, &BlueprintTextureRendererTemplate::create);
    ms_installed = true;
}

// deletes the camera
void BlueprintTextureRendererTemplate::remove()
{
    delete ms_camera;
    ms_camera = nullptr;
    ms_installed = false;
}

bool BlueprintTextureRendererTemplate::isInstalled() { return ms_installed; }

TextureRendererTemplate *BlueprintTextureRendererTemplate::create(Iff *iff, const char *name)
{
    return new BlueprintTextureRendererTemplate(iff, name);
}

BlueprintTextureRendererTemplate::BlueprintTextureRendererTemplate(Iff *iff, const char *name)
    : TextureRendererTemplate(name),
      m_cameraSetup(nullptr),
      m_prepareCommands(new PrepareCommandContainer),
      m_renderCommands(new RenderCommandContainer),
      m_shaderTemplates(new ShaderTemplateContainer),
      m_textureNames(new StringContainer),
      m_textures(new TextureContainer),
      m_vertexBuffers(new VertexBufferContainer),
      m_indexBuffers(new IndexBufferContainer),
      m_variableFactories(new VariableFactoryVector),
      m_sharedTextureRendererMap(new SharedTextureRendererMap)
{
    req(*iff, TAG_BTRT, "BlueprintTextureRendererTemplate");
    switch (iff->getCurrentName())
    {
        case TAG_0001:
            load_0001(iff);
            break;
        case TAG_0002:
            load_0002(iff);
            break;
        default:
            Fatal("render blueprint template version [%s] not supported", tagText(iff->getCurrentName()).c_str());
            break;
    }
    iff->exitForm();
}

BlueprintTextureRendererTemplate::~BlueprintTextureRendererTemplate()
{
    // release the remaining shared texture renderers (see the deviation note at the top of the file)
    std::vector<BlueprintSharedTextureRenderer *> shared;
    for (SharedTextureRendererMap::const_iterator i = m_sharedTextureRendererMap->begin(); i != m_sharedTextureRendererMap->end(); ++i)
        shared.push_back(i->second);
    for (size_t i = 0; i < shared.size(); ++i)
        shared[i]->release();
    delete m_sharedTextureRendererMap;

    deleteAll(m_variableFactories);
    deleteAll(m_indexBuffers);
    deleteAll(m_vertexBuffers);

    for (TextureContainer::iterator i = m_textures->begin(); i != m_textures->end(); ++i)
        if (*i)
            releaseTexture(*i);
    delete m_textures;

    delete m_textureNames;

    for (ShaderTemplateContainer::iterator i = m_shaderTemplates->begin(); i != m_shaderTemplates->end(); ++i)
        (*i)->release();
    delete m_shaderTemplates;

    deleteAll(m_renderCommands);
    deleteAll(m_prepareCommands);
    delete m_cameraSetup;
}

// Version 0001.  The version 0002 loader is the same code except for the DEST runtime formats (which both versions discard, see the top of the file).
// Both enter a FORM '0001' at the start: the 0002 loader of the retail build is a copy of the 0001 one, so a 'BTRT' / '0002' file can never load (the Iff does not
// find the FORM).  No shipped file is version 0002.
void BlueprintTextureRendererTemplate::load_0001(Iff *iff)
{
    req(*iff, TAG_0001, "BlueprintTextureRendererTemplate::load_0001");

    reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
    iff->read_uint32();                                                                 // ownership info, skipped
    iff->exitChunk();

    reqChunk(*iff, TAG_DEST, "BlueprintTextureRendererTemplate::load_0001");
    {
        const int destinationPreferredWidth = iff->read_int32();
        const int destinationPreferredHeight = iff->read_int32();
        const uint32_t runtimeFormatCount = iff->read_uint32();
        setDestinationPreferredWidth(destinationPreferredWidth);
        setDestinationPreferredHeight(destinationPreferredHeight);
        for (uint32_t i = 0; i < runtimeFormatCount; ++i)
            iff->read_uint32();                                                         // old format number (converted and then ignored)
        setDestinationRuntimeFormats(nullptr, static_cast<int>(runtimeFormatCount));
    }
    iff->exitChunk();

    req(*iff, TAG_SHTM, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int shaderTemplateCount = iff->read_int32();
        iff->exitChunk();
        if (shaderTemplateCount > 0)
            m_shaderTemplates->reserve(static_cast<size_t>(shaderTemplateCount));
        for (int i = 0; i < shaderTemplateCount; ++i)
            m_shaderTemplates->push_back(ShaderTemplateList::fetch(*iff));
    }
    iff->exitForm();

    req(*iff, TAG_TXTS, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int textureCount = iff->read_int32();
        for (int i = 0; i < textureCount; ++i)
        {
            m_textureNames->push_back(iff->read_string());
            m_textures->push_back(nullptr);                                              // fetched on first use
        }
        iff->exitChunk();
    }
    iff->exitForm();

    req(*iff, TAG_VBS, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int vertexBufferCount = iff->read_int32();
        iff->exitChunk();
        for (int i = 0; i < vertexBufferCount; ++i)
            m_vertexBuffers->push_back(new StaticVertexBuffer(*iff));
    }
    iff->exitForm();

    req(*iff, TAG_IBS, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int indexBufferCount = iff->read_int32();
        iff->exitChunk();
        for (int i = 0; i < indexBufferCount; ++i)
        {
            reqChunk(*iff, TAG_IDAT, "BlueprintTextureRendererTemplate::load_0001");
            const int indexCount = iff->read_int32();
            StaticIndexBuffer *const ib = new StaticIndexBuffer(indexCount);
            m_indexBuffers->push_back(ib);
            ib->lock();
            iff->read_bytes(ib->begin(), static_cast<size_t>(indexCount) * sizeof(Index));
            ib->unlock();
            iff->exitChunk();
        }
    }
    iff->exitForm();

    req(*iff, TAG_CAM, "BlueprintTextureRendererTemplate::load_0001");
    m_cameraSetup = CameraSetup::create_0001(iff);
    iff->exitForm();

    req(*iff, TAG_RCMS, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int renderCommandCount = iff->read_int32();
        iff->exitChunk();
        for (int i = 0; i < renderCommandCount; ++i)
            m_renderCommands->push_back(RenderCommand::createRenderCommand_0001(iff));
    }
    iff->exitForm();

    req(*iff, TAG_PCMS, "BlueprintTextureRendererTemplate::load_0001");
    {
        reqChunk(*iff, TAG_INFO, "BlueprintTextureRendererTemplate::load_0001");
        const int prepareCommandCount = iff->read_int32();
        iff->exitChunk();
        for (int i = 0; i < prepareCommandCount; ++i)
        {
            PrepareCommand *const prepareCommand = new PrepareCommand;
            prepareCommand->load_0001(iff, *this);
            m_prepareCommands->push_back(prepareCommand);
        }
    }
    iff->exitForm();

    iff->exitForm();
}

void BlueprintTextureRendererTemplate::load_0002(Iff *iff)
{
    load_0001(iff);
}

bool BlueprintTextureRendererTemplate::findVariableFactory(const std::string &variableName, bool variableIsPrivate, VariableFactory *&variableFactory, int &factoryIndex)
{
    const int factoryCount = static_cast<int>(m_variableFactories->size());
    for (factoryIndex = 0; factoryIndex < factoryCount; ++factoryIndex)
    {
        VariableFactory *const factory = (*m_variableFactories)[static_cast<size_t>(factoryIndex)];
        if (factory->getName() == variableName && factory->isPrivate() == variableIsPrivate)
        {
            variableFactory = factory;
            return true;
        }
    }
    variableFactory = nullptr;
    factoryIndex = -1;
    return false;
}

// an existing variable of the same name and privacy is reused WITHOUT checking its type or range
int BlueprintTextureRendererTemplate::submitRangedIntVariable(const std::string &variableName, int minValueInclusive, int maxValueExclusive, bool variableIsPrivate)
{
    VariableFactory *variableFactory = nullptr;
    int              factoryIndex = -1;
    if (findVariableFactory(variableName, variableIsPrivate, variableFactory, factoryIndex))
        return factoryIndex;
    m_variableFactories->push_back(new BasicRangedIntVariableFactory(variableName, variableIsPrivate, minValueInclusive, maxValueExclusive));
    return static_cast<int>(m_variableFactories->size()) - 1;
}

int BlueprintTextureRendererTemplate::submitPaletteColorVariable(const std::string &variableName, const char *palettePathName, bool variableIsPrivate)
{
    VariableFactory *variableFactory = nullptr;
    int              factoryIndex = -1;
    if (findVariableFactory(variableName, variableIsPrivate, variableFactory, factoryIndex))
        return factoryIndex;
    const PaletteArgb *const palette = PaletteArgbList::fetch(TemporaryCrcString(palettePathName, true));
    m_variableFactories->push_back(new PaletteColorVariableFactory(variableName, variableIsPrivate, palette));
    palette->release();
    return static_cast<int>(m_variableFactories->size()) - 1;
}

int BlueprintTextureRendererTemplate::getCustomizationVariableCount() const
{
    return static_cast<int>(m_variableFactories->size());
}

const std::string &BlueprintTextureRendererTemplate::getCustomizationVariableName(int index) const
{
    return (*m_variableFactories)[static_cast<size_t>(index)]->getName();
}

bool BlueprintTextureRendererTemplate::isCustomizationVariablePrivate(int index) const
{
    return (*m_variableFactories)[static_cast<size_t>(index)]->isPrivate();
}

CustomizationVariable *BlueprintTextureRendererTemplate::createCustomizationVariable(int index) const
{
    return (*m_variableFactories)[static_cast<size_t>(index)]->createCustomizationVariable();
}

// the new renderer gets its first reference here
TextureRenderer *BlueprintTextureRendererTemplate::createTextureRenderer() const
{
    TextureRenderer *const renderer = new BlueprintTextureRenderer(*this);
    renderer->fetch();
    return renderer;
}

// a variable that already exists in the customization data (by its short name) is left alone
void BlueprintTextureRendererTemplate::addCustomizationVariables(CustomizationData &customizationData) const
{
    for (VariableFactoryVector::const_iterator i = m_variableFactories->begin(); i != m_variableFactories->end(); ++i)
    {
        VariableFactory *const factory = *i;
        if (!customizationData.findConstVariable(factory->getName()))
            customizationData.addVariableTakeOwnership(factory->getName(), factory->createCustomizationVariable());
    }
}

const BlueprintSharedTextureRenderer *BlueprintTextureRendererTemplate::fetchSharedTextureRenderer(const IntVector &intValues) const
{
    BlueprintSharedTextureRenderer *renderer = nullptr;
    SharedTextureRendererMap::iterator lowerBound = m_sharedTextureRendererMap->lower_bound(&intValues);
    if (lowerBound != m_sharedTextureRendererMap->end() && !m_sharedTextureRendererMap->key_comp()(&intValues, lowerBound->first))
        renderer = lowerBound->second;
    else
    {
        renderer = new BlueprintSharedTextureRenderer(*this, intValues);
        m_sharedTextureRendererMap->insert(lowerBound, SharedTextureRendererMap::value_type(&renderer->getIntValues(), renderer));
    }
    renderer->fetch();
    return renderer;
}

void BlueprintTextureRendererTemplate::notifySharedTextureDestruction(const BlueprintSharedTextureRenderer *sharedTextureRenderer) const
{
    for (SharedTextureRendererMap::iterator i = m_sharedTextureRendererMap->begin(); i != m_sharedTextureRendererMap->end(); ++i)
        if (i->second == sharedTextureRenderer)
        {
            m_sharedTextureRendererMap->erase(i);
            return;
        }
}

void BlueprintTextureRendererTemplate::prepareShaders(const IntVector &intValues, ShaderVector &shaders) const
{
    for (PrepareCommandContainer::const_iterator i = m_prepareCommands->begin(); i != m_prepareCommands->end(); ++i)
        (*i)->execute(*this, intValues, shaders);
}

bool BlueprintTextureRendererTemplate::render(Texture *destinationTexture, const IntVector &intValues, ShaderVector &shaders) const
{
    bool endFrameSucceeded = true;
    const int mipmapLevelCount = destinationTexture->getMipmapLevelCount();
    for (int mipmapLevel = 0; mipmapLevel < mipmapLevelCount && endFrameSucceeded; ++mipmapLevel)
    {
        const BlueprintTextureRendererCamera *const camera = static_cast<const BlueprintTextureRendererCamera *>(m_cameraSetup->getCamera(*destinationTexture, intValues, mipmapLevel));

        Graphics::beginScene();
        Graphics::setRenderTarget(destinationTexture, CF_none, mipmapLevel);
        camera->callBeginScene();                                                            // Camera slot 23
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        Graphics::setCullMode(GCM_counterClockwise);
        for (RenderCommandContainer::const_iterator i = m_renderCommands->begin(); i != m_renderCommands->end(); ++i)
            (*i)->execute(*this, intValues, shaders);
        camera->callEndScene();                                                              // Camera slot 25
        Graphics::endScene();
        endFrameSucceeded = Graphics::copyRenderTargetToNonRenderTargetTexture();
        Graphics::setRenderTarget(nullptr, CF_none, 0);
    }
    return endFrameSucceeded;
}

const StaticVertexBuffer &BlueprintTextureRendererTemplate::getVertexBuffer(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_vertexBuffers->size()))
        Fatal("BlueprintTextureRendererTemplate::getVertexBuffer: index %d outside the %d vertex buffers", index, static_cast<int>(m_vertexBuffers->size()));
    return *(*m_vertexBuffers)[static_cast<size_t>(index)];
}

const StaticIndexBuffer &BlueprintTextureRendererTemplate::getIndexBuffer(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_indexBuffers->size()))
        Fatal("BlueprintTextureRendererTemplate::getIndexBuffer: index %d outside the %d index buffers", index, static_cast<int>(m_indexBuffers->size()));
    return *(*m_indexBuffers)[static_cast<size_t>(index)];
}

// the texture is fetched on first use and cached (the cache keeps one reference); the caller gets an extra reference
const Texture *BlueprintTextureRendererTemplate::fetchTexture(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_textures->size()))
        Fatal("BlueprintTextureRendererTemplate::fetchTexture: index %d outside the %d textures", index, static_cast<int>(m_textures->size()));
    const Texture *texture = (*m_textures)[static_cast<size_t>(index)];
    if (!texture)
    {
        texture = ShaderHost::services().fetchTextureByName((*m_textureNames)[static_cast<size_t>(index)].c_str());     // TextureList::fetch(const char *)
        (*m_textures)[static_cast<size_t>(index)] = texture;
    }
    ShaderHost::services().textureFetch(texture);                                            // Texture::fetch
    return texture;
}

// ---- reconstruction helper: the canonical structure description compared by the tests ----------------------------------------------------------------------------
void BlueprintTextureRendererTemplate::describe(std::vector<std::string> &lines) const
{
    lines.push_back(fmt("dest %dx%d", getDestinationPreferredWidth(), getDestinationPreferredHeight()));
    for (size_t i = 0; i < m_shaderTemplates->size(); ++i)
        lines.push_back(fmt("shader[%d] %s", static_cast<int>(i), (*m_shaderTemplates)[i]->getName().getString()));
    for (size_t i = 0; i < m_textureNames->size(); ++i)
        lines.push_back(fmt("texture[%d] %s", static_cast<int>(i), (*m_textureNames)[i].c_str()));
    for (size_t i = 0; i < m_vertexBuffers->size(); ++i)
        lines.push_back(fmt("vb[%d] vertices=%d", static_cast<int>(i), (*m_vertexBuffers)[i]->getNumberOfVertices()));
    for (size_t i = 0; i < m_indexBuffers->size(); ++i)
    {
        const StaticIndexBuffer &ib = *(*m_indexBuffers)[i];
        ib.lockReadOnly();
        uint32_t sum = 0;
        for (const Index *p = ib.beginReadOnly(); p != ib.endReadOnly(); ++p)
            sum = sum * 31u + *p;
        ib.unlock();
        lines.push_back(fmt("ib[%d] indices=%d hash=%08x", static_cast<int>(i), ib.getNumberOfIndices(), sum));
    }
    std::string text;
    m_cameraSetup->describe(text);
    lines.push_back("camera " + text);
    for (size_t i = 0; i < m_renderCommands->size(); ++i)
    {
        (*m_renderCommands)[i]->describe(text);
        lines.push_back(fmt("render[%d] ", static_cast<int>(i)) + text);
    }
    for (size_t i = 0; i < m_prepareCommands->size(); ++i)
    {
        (*m_prepareCommands)[i]->describe(text);
        lines.push_back(fmt("prepare[%d] ", static_cast<int>(i)) + text);
    }
    for (size_t i = 0; i < m_variableFactories->size(); ++i)
    {
        (*m_variableFactories)[i]->describe(text);
        lines.push_back(fmt("%d: ", static_cast<int>(i)) + text);
    }
}
