// VertexBufferVector ctor (one buffer), ctor (two buffers), dtor
// VertexBufferVector.h -- the vertex buffers of one multi-stream draw: Graphics::setVertexBuffer(const VertexBufferVector &) (Gl_api slot 63) binds
// every buffer of the vector to its own stream; Graphics::createVertexBufferVectorData builds the plugin's vertex declaration for it.
//
#ifndef SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERVECTOR_H
#define SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERVECTOR_H

class HardwareVertexBuffer;

class VertexBufferVectorGraphicsData
{
public:
    virtual ~VertexBufferVectorGraphicsData();          // the plugin's destructor chain ends here (an empty body, exported)
};

class VertexBufferVector
{
public:
    explicit VertexBufferVector(HardwareVertexBuffer &vertexBuffer);
    VertexBufferVector(HardwareVertexBuffer &vertexBuffer0, HardwareVertexBuffer &vertexBuffer1);
    ~VertexBufferVector();

    int getNumberOfVertexBuffers() const;
    HardwareVertexBuffer *getVertexBuffer(int index) const;
    VertexBufferVectorGraphicsData *getGraphicsData() const { return m_graphicsData; }

private:
    VertexBufferVector(const VertexBufferVector &);
    VertexBufferVector &operator=(const VertexBufferVector &);

    struct BufferList                                   // the STLport vector<HardwareVertexBuffer *> object the plugin reads
    {
        HardwareVertexBuffer **m_begin;                 // +0
        HardwareVertexBuffer **m_end;                   // +4
        HardwareVertexBuffer **m_endOfStorage;          // +8
    };

    BufferList                     *m_vertexBuffers;    // +0
    VertexBufferVectorGraphicsData *m_graphicsData;     // +4
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(VertexBufferVector) == 8, "VertexBufferVector is 8 bytes (the plugin reads +0 and +4)");
#endif

#endif
