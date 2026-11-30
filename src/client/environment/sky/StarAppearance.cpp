// StarAppearance.cpp -- see StarAppearance.h.
#include "StarAppearance.h"

#include "Camera.h"
#include "Colors.h"
#include "DynamicVertexBuffer.h"
#include "ExitChain.h"
#include "Graphics.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "SkyMath.h"
#include "Sphere.h"
#include "StarField.h"
#include "StaticShader.h"
#include "SystemVertexBuffer.h"
#include "Tag.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferFormat.h"

#include <cstring>

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;                      // 'MAIN'
    bool s_noRenderStars = false;
    bool s_reportStars = false;                           // registered, never read
    DynamicVertexBuffer *s_dynamicVertexBuffer = nullptr;

    // position | color0
    VertexBufferFormat getStarVertexBufferFormat()
    {
        VertexBufferFormat format;
        format.setFlags(9);
        return format;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
class StarAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    LocalShaderPrimitive(const StarAppearance &owner, int numberOfVertices, uint32_t maskLow, uint32_t maskHigh) :
        ShaderPrimitive(),
        m_owner(owner),
        m_numberOfVertices(numberOfVertices),
        m_maskLow(maskLow),
        m_maskHigh(maskHigh)
    {
    }

    virtual ~LocalShaderPrimitive() {}

    virtual const StaticShader &prepareToView() const { return m_owner.m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return 0; }

    virtual void prepareToDraw() const
    {
        DynamicVertexBuffer *const buffer = s_dynamicVertexBuffer;
        Transform transform = m_owner.getTransform_w();
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        if (!m_owner.m_space)
            transform.resetRotate_l2p();

        buffer->lock(m_numberOfVertices);
        {
            VertexBufferWriteIterator iterator = buffer->begin();
            uint8_t *destination = static_cast<uint8_t *>(iterator.getDataPointer());
            const int vertexSize = iterator.getDescriptor()->vertexSize;
            uint32_t bitLow = 1;
            uint32_t bitHigh = 0;
            for (int bin = 0; bin < cms_numberOfBins; ++bin)
            {
                if ((m_maskLow & bitLow) != 0 || (m_maskHigh & bitHigh) != 0)
                {
                    const SystemVertexBuffer *const vertexBuffer = m_owner.m_bins[bin]->vertexBuffer;
                    const int count = vertexBuffer->getNumberOfVertices();
                    const VertexBufferReadIterator source = vertexBuffer->beginReadOnly();
                    const size_t bytes = static_cast<size_t>(vertexSize) * static_cast<size_t>(count);
                    std::memcpy(destination, source.getDataPointer(), bytes);
                    destination += bytes;
                }
                bitHigh = (bitHigh << 1) | (bitLow >> 31);
                bitLow <<= 1;
            }
        }
        buffer->unlock();

        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
        Graphics::setVertexBuffer(*buffer);
    }

    virtual void draw() const
    {
        const float oldPointSize = Graphics::getPointSize();
        Graphics::setPointSize(2.0f);
        const bool oldPointSprite = Graphics::getPointSpriteEnable();
        Graphics::setPointSpriteEnable(true);
        bool fogEnabled = false;
        float fogDensity = 0.0f;
        PackedArgb fogColor;
        Graphics::getFog(fogEnabled, fogDensity, fogColor);
        Graphics::setFog(false, fogDensity, fogColor);
        Graphics::drawPointList();
        Graphics::setFog(fogEnabled, fogDensity, fogColor);
        Graphics::setPointSize(oldPointSize);
        Graphics::setPointSpriteEnable(oldPointSprite);
    }

    int getNumberOfVertices() const { return m_numberOfVertices; }
    uint32_t getMaskLow() const { return m_maskLow; }
    uint32_t getMaskHigh() const { return m_maskHigh; }

private:
    const StarAppearance &m_owner;     // +4
    int                   m_numberOfVertices;   // +8
    uint32_t              m_maskLow;   // +0x10
    uint32_t              m_maskHigh;  // +0x14

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
// the pool is a MemoryBlockManager; plain operator new here
void StarAppearance::install()
{
    ExitChain::add(&StarAppearance::remove, "StarAppearanceNamespace::remove");
    s_dynamicVertexBuffer = new DynamicVertexBuffer(getStarVertexBufferFormat());
}

void StarAppearance::remove()
{
    delete s_dynamicVertexBuffer;
    s_dynamicVertexBuffer = nullptr;
}

void StarAppearance::setNoRenderStars(bool value) { s_noRenderStars = value; }
bool StarAppearance::getNoRenderStars() { return s_noRenderStars; }
DynamicVertexBuffer *StarAppearance::getDynamicVertexBuffer() { return s_dynamicVertexBuffer; }

StarAppearance::StarAppearance(const char *colorRampFileName, int numberOfStars, bool space) :
    Appearance(nullptr),
    m_dpvsObject(nullptr),
    m_shader(ShaderTemplateList::fetchModifiableShader("shader/stars.sht")),
    m_primitives(new PrimitiveVector),
    m_space(space),
    m_textureFactor(0)
{
    std::memset(m_bins, 0, sizeof(m_bins));
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);

    // the star data: deterministic positions and colours, sorted into 64 bins
    const StarField field(colorRampFileName, numberOfStars);
    for (int index = 0; index < cms_numberOfBins; ++index)
    {
        const std::vector<StarVertex> &stars = field.getBin(index);
        if (stars.empty())
            continue;
        Bin *const bin = new Bin;
        std::memset(bin, 0, sizeof(*bin));
        m_bins[index] = bin;
        bin->vertexBuffer = new SystemVertexBuffer(getStarVertexBufferFormat(), static_cast<int>(stars.size()));
        VertexBufferWriteIterator v = bin->vertexBuffer->beginWriteOnly();
        for (size_t i = 0; i < stars.size(); ++i, ++v)
        {
            v.setPosition(stars[i].x, stars[i].y, stars[i].z);
            v.setColor0(stars[i].color);
        }
        const Sphere sphere = field.getBinSphere(index);
        bin->x = sphere.getCenter().x;
        bin->y = sphere.getCenter().y;
        bin->z = sphere.getCenter().z;
        bin->radius = sphere.getRadius();
    }
}

StarAppearance::~StarAppearance()
{
    ClientObjectDpvs::release(m_dpvsObject);
    m_shader->release();
    for (int index = 0; index < cms_numberOfBins; ++index)
    {
        if (m_bins[index])
        {
            delete m_bins[index]->vertexBuffer;
            delete m_bins[index];
        }
    }
    for (PrimitiveVector::iterator i = m_primitives->begin(); i != m_primitives->end(); ++i)
        delete *i;
    m_primitives->clear();
    delete m_primitives;
}

DPVS::Object *StarAppearance::getDpvsObject() const { return m_dpvsObject; }

void StarAppearance::setAlpha(bool, float, bool, float alphaAlpha)
{
    const uint32_t alpha = static_cast<uint32_t>(static_cast<uint8_t>(static_cast<int>(alphaAlpha * 255.0f)));
    const uint32_t factor = (alpha << 24) | (PackedArgb::solidWhite.getArgb() & 0xffffff);
    if (factor != m_textureFactor)
    {
        StaticShader *const staticShader = m_shader->getStaticShader();
        if (staticShader->hasTextureFactor(TAG_MAIN))
        {
            m_textureFactor = factor;
            staticShader->setTextureFactor(TAG_MAIN, factor);
        }
    }
}

void StarAppearance::render() const
{
    for (PrimitiveVector::iterator i = m_primitives->begin(); i != m_primitives->end(); ++i)
        delete *i;
    m_primitives->clear();

    if (s_noRenderStars)
        return;

    const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
    int vertices = 0;
    uint32_t maskLow = 0;
    uint32_t maskHigh = 0;
    uint32_t bitLow = 1;
    uint32_t bitHigh = 0;
    const Transform &transform = m_space ? getTransform_w() : Transform::identity;

    for (int index = 0; index < cms_numberOfBins; ++index)
    {
        const Bin *const bin = m_bins[index];
        if (bin)
        {
            SystemVertexBuffer *const vertexBuffer = bin->vertexBuffer;
            // the bin centre rotated by the appearance transform (no translation), then into camera space
            const float rz = transform.matrix[2][2] * bin->z + transform.matrix[2][0] * bin->x + transform.matrix[2][1] * bin->y;
            const float ry = transform.matrix[1][2] * bin->z + transform.matrix[1][0] * bin->x + transform.matrix[1][1] * bin->y;
            const float rx = bin->x * transform.matrix[0][0] + transform.matrix[0][2] * bin->z + transform.matrix[0][1] * bin->y;
            const Vector center_c = SkyMath::rotateP2L(camera.getTransform_o2w(), Vector(rx, ry, rz));
            const Sphere sphere(center_c, bin->radius);
            if (camera.testVisibility_c(sphere))
            {
                const int vertexSize = vertexBuffer->getDescriptorPointer()->vertexSize;
                if (0x20000 < vertexSize * (vertexBuffer->getNumberOfVertices() + vertices))
                {
                    LocalShaderPrimitive *const primitive = new LocalShaderPrimitive(*this, vertices, maskLow, maskHigh);
                    m_primitives->push_back(primitive);
                    ShaderPrimitiveSorter::add(*primitive);
                    vertices = 0;
                    maskLow = 0;
                    maskHigh = 0;
                }
                vertices += vertexBuffer->getNumberOfVertices();
                maskLow |= bitLow;
                maskHigh |= bitHigh;
            }
        }
        bitHigh = (bitHigh << 1) | (bitLow >> 31);
        bitLow <<= 1;
    }

    if (vertices != 0)
    {
        LocalShaderPrimitive *const primitive = new LocalShaderPrimitive(*this, vertices, maskLow, maskHigh);
        m_primitives->push_back(primitive);
        ShaderPrimitiveSorter::add(*primitive);
    }
}

int StarAppearance::getNumberOfBinVertices(int bin) const { return m_bins[bin] ? m_bins[bin]->vertexBuffer->getNumberOfVertices() : 0; }

bool StarAppearance::getBinSphere(int bin, float &x, float &y, float &z, float &radius) const
{
    if (!m_bins[bin])
        return false;
    x = m_bins[bin]->x;
    y = m_bins[bin]->y;
    z = m_bins[bin]->z;
    radius = m_bins[bin]->radius;
    return true;
}

const SystemVertexBuffer *StarAppearance::getBinVertexBuffer(int bin) const { return m_bins[bin] ? m_bins[bin]->vertexBuffer : nullptr; }
int StarAppearance::getNumberOfPrimitives() const { return static_cast<int>(m_primitives->size()); }
const ShaderPrimitive *StarAppearance::getPrimitive(int index) const { return (*m_primitives)[static_cast<size_t>(index)]; }
