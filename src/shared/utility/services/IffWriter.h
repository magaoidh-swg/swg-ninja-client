// IffWriter.h -- the write side of the original Iff class, limited to what the sharedUtility services and sharedInputMap use, plus
// the read helpers (vector/quaternion/transform/unicode) the repo's reader lacks.  (The header-only copy of client-input,
// src/shared/inputMap/IffWriter.h, was folded into this class at integration: same bytes, one global IffWriter.)
#ifndef SWG_UTILITY_SERVICES_IFFWRITER_H
#define SWG_UTILITY_SERVICES_IFFWRITER_H

#include "Iff.h"
#include "Quaternion.h"
#include "Transform.h"
#include "Vector.h"
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

template <class T> struct IffWriterTypeIdentity { typedef T type; };

class IffWriter
{
public:
    IffWriter();

    void insertForm(Tag name);
    void insertChunk(Tag name);
    void exitForm();
    void exitChunk();

    void insertChunkData(const void *data, size_t length);
    void insertChunkData(int32_t value);
    void insertChunkData(uint32_t value);
    void insertChunkData(float value);
    void insertChunkData(bool value);                     // one byte
    // The original's templated Iff::insertChunkData<T>: sizeof(T) bytes as in memory (little endian).  T is in a non-deduced
    // context, so only calls that name it (insertChunkData<uint8_t>(x), as sharedInputMap's writers do) select this form and the
    // untemplated overloads above keep their resolution for every other call.
    template <class T>
    void insertChunkData(typename IffWriterTypeIdentity<T>::type value)
    {
        static_assert(std::is_trivially_copyable<T>::value, "IffWriter::insertChunkData<T> needs a trivially copyable T");
        put(&value, sizeof(T));
    }
    void insertChunkString(const char *string);           // bytes + NUL
    void insertChunkString(const std::u16string &string); // int32 count + UTF-16 units
    void insertChunkFloatVector(const Vector &v);
    void insertChunkFloatQuaternion(const Quaternion &q);
    void insertChunkFloatTransform(const Transform &t);
    // Reconstruction helper (no single original counterpart): appends a complete, already framed IFF block (e.g. the FORM image WaveForm::write produces, which
    // the original writes straight into the Iff) at the current position of the open form / chunk.  Added for the particle writers.
    void insertBlock(const std::vector<uint8_t> &completeIffBlock);

    const std::vector<uint8_t> &data() const { return m_data; }
    bool isBalanced() const { return m_open.empty(); }

    // Iff::write(fileName, makeDirectory): creates the directory when asked; false when the file cannot be written.
    bool write(const char *fileName, bool makeDirectory) const;

private:
    void put(const void *p, size_t n);
    void putBe32(uint32_t v);
    struct Open { size_t sizeOffset; bool isForm; Tag name; };
    std::vector<uint8_t> m_data;
    std::vector<Open> m_open;
};

namespace IffRead
{
    Vector     floatVector(Iff &iff);        // 3 floats
    Quaternion floatQuaternion(Iff &iff);    // 4 floats read in order w, x, y, z -> Quaternion(w, x, y, z)
    Transform  floatTransform(Iff &iff);     // 12 floats row by row (identity-initialised like)
    std::u16string unicodeString(Iff &iff);  // int32 count + 2*count bytes
    // reads up to (and consumes) the next NUL inside the current chunk; unlike Iff::read_string it stops at the chunk end
    std::string cString(Iff &iff);
    // port: every block header must fit, sizes must not exceed the remaining bytes, FORM contents are checked
    // recursively.  Operates on the raw bytes.
    bool isStructureValid(const uint8_t *data, size_t length);
}

#endif
