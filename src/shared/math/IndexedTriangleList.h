// IndexedTriangleList.h -- triangle soup (vertex list + index list), sharedMath IndexedTriangleList (FORM IDTL).
#ifndef SWG_SHARED_MATH_INDEXEDTRIANGLELIST_H
#define SWG_SHARED_MATH_INDEXEDTRIANGLELIST_H

#include "Vector.h"
#include "Tag.h"
#include <cstdint>
#include <vector>

class Iff;

class IndexedTriangleList
{
public:
    IndexedTriangleList();
    explicit IndexedTriangleList(Iff &iff);      // default state, then load
    ~IndexedTriangleList() = default;            // destroys and frees both lists

    // empties both lists (the capacity is kept)
    void clear();
    // load_0000: clear, then FORM IDTL > 0000 > { VERT: n * Vector, INDX: n * int32 }.  Counts come
    // from the chunk lengths (length / 12 and length / 4).  Any other version form is skipped silently (the shipped build has no
    // fatal for it).
    void load(Iff &iff);

    // FORM IDTL > FORM 0000 > VERT (insertChunkFloatVector each) > INDX (4 byte ints).  `Writer` is the IffWriter of
    // src/shared/utility/services (insertForm/insertChunk/insertChunkFloatVector/insertChunkData/exitChunk/exitForm); a template so
    // that sharedMath does not link the writer.
    template <class Writer>
    void write(Writer &iff) const
    {
        iff.insertForm(tagIDTL());
        iff.insertForm(tag0000());
        iff.insertChunk(tagVERT());
        for (size_t i = 0; i < m_vertices.size(); ++i)
            iff.insertChunkFloatVector(m_vertices[i]);
        iff.exitChunk();
        iff.insertChunk(tagINDX());
        for (size_t i = 0; i < m_indices.size(); ++i)
            iff.insertChunkData(static_cast<int32_t>(m_indices[i]));
        iff.exitChunk();
        iff.exitForm();
        iff.exitForm();
    }

    // Strips and fans with fewer than three
    // vertices/indices add nothing (the original, built without the DEBUG_FATAL, would run off its arrays: not reproduced).
    void addTriangleList(const Vector *vertices, int numberOfVertices);
    void addTriangleStrip(const Vector *vertices, int numberOfVertices);
    void addTriangleFan(const Vector *vertices, int numberOfVertices);
    void addIndexedTriangleList(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices);
    void addIndexedTriangleStrip(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices);
    void addIndexedTriangleFan(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices);

    IndexedTriangleList *clone() const;                    // new object, then copy
    void copy(const IndexedTriangleList &other);           // flag, epsilon, both lists
    IndexedTriangleList &operator=(const IndexedTriangleList &other) { copy(other); return *this; }

    // The first overload uses this list's own index list.  The nearest hit of the segment start->end against every front-facing
    // (direction . normal < 0) triangle; result is the closest intersection.
    bool collide(const Vector &start, const Vector &end, Vector &result) const;
    bool collide(const Vector &start, const Vector &end, const std::vector<int32_t> &indices, Vector &result) const;

    // m_mergeVertices / m_epsilon have no standalone accessor function in the binary (the creators write the fields directly).
    void setMergeVertices(bool merge, float epsilon) { m_mergeVertices = merge; m_epsilon = epsilon; }
    bool getMergeVertices() const { return m_mergeVertices; }
    float getEpsilon() const { return m_epsilon; }

    std::vector<Vector>        &getVertices() { return m_vertices; }
    const std::vector<Vector>  &getVertices() const { return m_vertices; }
    std::vector<int32_t>       &getIndices() { return m_indices; }
    const std::vector<int32_t> &getIndices() const { return m_indices; }

private:
    static Tag tagIDTL();
    static Tag tag0000();
    static Tag tagVERT();
    static Tag tagINDX();
    void addVertices(const Vector *vertices, int numberOfVertices, std::vector<int32_t> &outIndices);

    bool                 m_mergeVertices;   // +0
    float                m_epsilon;         // +4
    std::vector<Vector>  m_vertices;        // original: pointer at +8
    std::vector<int32_t> m_indices;         // original: pointer at +0xc
};

#endif
