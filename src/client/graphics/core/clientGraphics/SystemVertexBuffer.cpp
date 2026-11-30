#include "clientGraphics/SystemVertexBuffer.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Vector.h"

#include <map>
#include <mutex>

namespace
{
    MemoryBlockManager                              *ms_memoryBlockManager;
    std::map<uint32_t, VertexBufferDescriptor>      *ms_descriptorMap;        // key = format flags
    std::mutex                                       ms_criticalSection;      // CRITICAL_SECTION
}

void SystemVertexBuffer::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("SystemVertexBuffer", true, memoryBlockElementSize<SystemVertexBuffer>(0x18), 0, 0, 0);
    ms_descriptorMap = new std::map<uint32_t, VertexBufferDescriptor>();
    ExitChain::add(&SystemVertexBuffer::remove, "SystemVertexBuffer::remove()", 0, false);
}

void SystemVertexBuffer::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
    delete ms_descriptorMap;
    ms_descriptorMap = nullptr;
}

void *SystemVertexBuffer::operator new(size_t) { return ms_memoryBlockManager->allocate(false); }
void SystemVertexBuffer::operator delete(void *pointer) { ms_memoryBlockManager->free(pointer); }

int SystemVertexBuffer::getDescriptorVertexSize(const VertexBufferFormat &format)
{
    return lookupDescriptor(format).vertexSize;
}

// packed layout, cached per format.
//   offsets in order: position(12) [ooz(4)] [normal(12)] [color0(4)] [color1(4)] then each texture set (4 * dimension); absent -> -1.
const VertexBufferDescriptor &SystemVertexBuffer::lookupDescriptor(const VertexBufferFormat &format)
{
    std::lock_guard<std::mutex> lock(ms_criticalSection);
    const uint32_t flags = format.getFlags();
    std::map<uint32_t, VertexBufferDescriptor>::iterator found = ms_descriptorMap->find(flags);
    if (found != ms_descriptorMap->end())
        return found->second;

    VertexBufferDescriptor d;                  // all offsets -1, size 0
    int size = 0;
    if (flags & 1)
    {
        d.offsetPosition = static_cast<int8_t>(size);
        size += 12;
    }
    if ((flags >> 1) & 1)
    {
        d.offsetOoz = static_cast<int8_t>(size);
        size += 4;
    }
    if ((flags >> 2) & 1)
    {
        d.offsetNormal = static_cast<int8_t>(size);
        size += 12;
    }
    if ((flags >> 3) & 1)
    {
        d.offsetColor0 = static_cast<int8_t>(size);
        size += 4;
    }
    if ((flags >> 4) & 1)
    {
        d.offsetColor1 = static_cast<int8_t>(size);
        size += 4;
    }
    const int sets = static_cast<int>((flags >> 8) & 0xf);
    for (int i = 0; i < sets; ++i)
    {
        d.offsetTextureCoordinateSet[i] = static_cast<int8_t>(size);
        size += (static_cast<int>((flags >> (12 + 2 * i)) & 3) + 1) * 4;
    }
    d.vertexSize = static_cast<int8_t>(size);
    return ms_descriptorMap->insert(std::make_pair(flags, d)).first->second;
}

SystemVertexBuffer::SystemVertexBuffer(const VertexBufferFormat &format, int numberOfVertices, MemoryBlockManager *memoryBlockManager)
: VertexBuffer(format), m_dataMemoryBlockManager(memoryBlockManager), m_numberOfVertices(numberOfVertices), m_data(nullptr)
{
    m_descriptor = &lookupDescriptor(format);
    if (m_dataMemoryBlockManager != nullptr)
        m_data = static_cast<uint8_t *>(m_dataMemoryBlockManager->allocate(false));
    else
        m_data = new uint8_t[static_cast<size_t>(m_descriptor->vertexSize) * static_cast<size_t>(m_numberOfVertices)];
}

SystemVertexBuffer::~SystemVertexBuffer()
{
    if (m_dataMemoryBlockManager != nullptr)
        m_dataMemoryBlockManager->free(m_data);
    else
        delete[] m_data;
    m_data = nullptr;
}

VertexBufferWriteIterator SystemVertexBuffer::preLoad(int)
{
    return VertexBufferWriteIterator(*this, nullptr);
}

void SystemVertexBuffer::postLoad() {}

// The compiled comparisons are fcomp/fnstsw/test ah,5/jnp: a component is replaced only when the vertex value is strictly
// smaller (min) or the running maximum is strictly smaller than it (max); NaN never replaces anything.
void SystemVertexBuffer::getMinMax(Vector &minExtent, Vector &maxExtent) const
{
    if (m_numberOfVertices == 0)
    {
        minExtent = Vector::zero;
        maxExtent = Vector::zero;
        return;
    }
    VertexBufferReadIterator v = beginReadOnly();
    minExtent = v.getPosition();
    maxExtent = minExtent;
    const VertexBufferReadIterator e = endReadOnly();
    for (++v; v != e; ++v)
    {
        const Vector &p = v.getPosition();
        if (p.x < minExtent.x) minExtent.x = p.x;
        if (p.y < minExtent.y) minExtent.y = p.y;
        if (p.z < minExtent.z) minExtent.z = p.z;
        if (maxExtent.x < p.x) maxExtent.x = p.x;
        if (maxExtent.y < p.y) maxExtent.y = p.y;
        if (maxExtent.z < p.z) maxExtent.z = p.z;
    }
}

void SystemVertexBuffer::write(std::vector<uint8_t> &out) const
{
    VertexBuffer::write(out, beginReadOnly(), m_numberOfVertices);
}
