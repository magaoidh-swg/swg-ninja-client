#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/Graphics.h"

#include <cstring>

HardwareIndexBuffer::~HardwareIndexBuffer() {}

StaticIndexBufferGraphicsData::~StaticIndexBufferGraphicsData() {}
DynamicIndexBufferGraphicsData::~DynamicIndexBufferGraphicsData() {}

StaticIndexBuffer::StaticIndexBuffer(int numberOfIndices)
: HardwareIndexBuffer(T_static), m_numberOfIndices(numberOfIndices), m_graphicsData(nullptr), m_indexData(nullptr), m_readOnly(false)
{
    m_graphicsData = Graphics::createIndexBufferData(*this);
}

// clears the lock pointer, deletes the plugin data
StaticIndexBuffer::~StaticIndexBuffer()
{
    m_indexData = nullptr;
    delete m_graphicsData;
}

void StaticIndexBuffer::lock()
{
    m_readOnly = false;
    m_indexData = m_graphicsData->lock(false);
}

void StaticIndexBuffer::lockReadOnly() const
{
    m_readOnly = true;
    m_indexData = m_graphicsData->lock(true);
}

void StaticIndexBuffer::unlock() const
{
    m_graphicsData->unlock();
    m_indexData = nullptr;
}

DynamicIndexBuffer::DynamicIndexBuffer()
: HardwareIndexBuffer(T_dynamic), m_graphicsData(nullptr), m_numberOfIndices(0), m_indexData(nullptr)
{
    m_graphicsData = Graphics::createIndexBufferData();
}

DynamicIndexBuffer::~DynamicIndexBuffer()
{
    m_indexData = nullptr;
    delete m_graphicsData;
}

void DynamicIndexBuffer::lock(int numberOfIndices)
{
    m_numberOfIndices = numberOfIndices;
    m_indexData = m_graphicsData->lock(m_numberOfIndices);
}

void DynamicIndexBuffer::unlock() const
{
    m_graphicsData->unlock();
    m_indexData = nullptr;
}

// memcpy(m_indexData + destinationIndex, source + sourceIndex, numberOfIndices * 2)
void DynamicIndexBuffer::copyIndices(int destinationIndex, const Index *sourceIndexBuffer, int sourceIndex, int numberOfIndices)
{
    std::memcpy(m_indexData + destinationIndex, sourceIndexBuffer + sourceIndex, static_cast<size_t>(numberOfIndices) * sizeof(Index));
}

// 0 count, +4 operator new(count * 2)
SystemIndexBuffer::SystemIndexBuffer(int numberOfIndices) : m_numberOfIndices(numberOfIndices), m_data(new Index[numberOfIndices]) {}
SystemIndexBuffer::~SystemIndexBuffer() { delete[] m_data; }

void SystemIndexBuffer::copyIndices(int destinationIndex, const Index *sourceIndexBuffer, int sourceIndex, int numberOfIndices)
{
    std::memcpy(m_data + destinationIndex, sourceIndexBuffer + sourceIndex, static_cast<size_t>(numberOfIndices) * sizeof(Index));
}
