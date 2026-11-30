// Iff.h -- SOE's IFF container reader/writer (the binary-faithful sharedFile Iff).
//
// Object layout (sizeof == 0x1c, no vptr) -- asserted in Iff.cpp:
//   +0x00 char *fileName        +0x04 int maxStackDepth (0x40, +0x10 per growth)   +0x08 int stackDepth
//   +0x0c Stack *stack          +0x10 int length (size of data)                    +0x14 byte *data
//   +0x18 bool inChunk          +0x19 bool growable   +0x1a bool nonlinear   +0x1b bool ownsData
// Stack entry (0xc bytes): { int start (absolute offset of the payload), int length (payload size), int used (cursor) }.
// Blocks on disk: tag (4 bytes), big-endian size (4 bytes), payload; a FORM payload starts with its 4 byte type tag.
//
//   * enterForm/enterChunk return false SILENTLY on any mismatch (the retail build has no fatal path in these functions);
//     the third `optional` argument is accepted (the original pops it with `ret 0xc`) and ignored.
//   * the typed read_* helpers (read_int32 ...) are inlined everywhere in the binary: they are plain read_misc calls and
//     have no bounds check (a read past the end of the chunk reads whatever follows).
//   * open(AbstractFile&) sets stack[0].length to the FILE length; the constructor from memory (newDataSize, newData) uses
//     calculateRawDataSize() (the sum of the top-level blocks).
//   * isValid / validateIff is the recursive size check (see the function table).
//
// Function table
//   Iff::install (empty)  calculateRawDataSize  readBigEndianUint32  validateStructure
//   isValid(fileName)  Iff  Iff(newDataSize, newData, ownsData)  Iff(fileName, optional)
//   Iff(initialSize, growable, clearDataBuffer)  ~Iff  open(fileName, optional)
//   open(AbstractFile&)  open(AbstractFile&, fileName)  close  write  fatal
//   formatLocation  getFirstTag  getLength  getSecondTag  adjustDataAsNeeded
//   insertIff  insertForm  insertChunk  insertChunkData  insertChunkFloatVector
//   insertChunkFloatVectorArgb  insertChunkFloatTransform  insertChunkFloatQuaternion
//   insertChunkString(char*)  insertChunkString(Unicode)  deleteChunkData
//   seekWithinChunk  goToTopOfForm  atEndOfForm  getNumberOfBlocksLeft
//   getBlockName  isCurrentChunk  isCurrentForm  growStackAsNeeded
//   enterForm  exitForm  enterChunk  exitChunk
//   goForward  seek  getChunkLengthTotal  getChunkLengthLeft  read_misc
//   read_floatVector(count)  read_floatTransform(count)  read_floatQuaternion(count)
//   read_floatTransform  read_floatQuaternion  read_string(char*)  read_string
//   read_string(std::string&)  read_stdstring  read_string(Unicode::String&)
//   read_unicodeString  read_floatVector  read_floatVectorArgb
#ifndef SWG_SHAREDFILE_IFF_H
#define SWG_SHAREDFILE_IFF_H

#include <cstddef>
#include <cstdint>
#include <string>
#include "AbstractFile.h"
#include "SharedFileSupport.h"
#include "Tag.h"
#include "Unicode.h"

class Iff
{
public:
    enum BlockType { BT_either = 0, BT_form = 1, BT_chunk = 2 };
    enum SeekType { ST_begin = 0, ST_current = 1, ST_end = 2 };

    struct Stack
    {
        int start;
        int length;
        int used;
    };

    static void install();
    static bool isValid(const char *fileName);
    static bool validateStructure(const byte *data, int length);   // a free function in the original

    Iff();
    Iff(int newDataSize, const byte *newData, bool iffOwnsData = true);
    explicit Iff(const char *fileName, bool optional = false);
    Iff(int initialSize, bool growable, bool clearDataBuffer);
    ~Iff();

    const char *getFileName() const { return m_fileName; }
    bool open(const char *fileName, bool optional = false);
    void open(AbstractFile &file);
    void open(AbstractFile &file, const char *fileName);
    void close();
    bool write(const char *fileName, bool optional = false);

    const byte *getRawData() const { return m_data; }
    int getRawDataSize() const { return m_stack[0].length; }
    void formatLocation(char *buffer, int bufferLength) const;

    // writing
    void insertIff(const Iff *iff);
    void insertForm(Tag name, bool shouldEnterForm = true);
    void insertChunk(Tag name, bool shouldEnterChunk = true);
    void insertChunkData(const void *data, int length);
    void insertChunkFloatVector(const float *xyz);
    void insertChunkFloatVectorArgb(const float *argb);
    void insertChunkFloatTransform(const float *matrix12);   // 12 floats, row-major 3x4
    void insertChunkFloatQuaternion(const float *wxyz);
    void insertChunkString(const char *string);
    void insertChunkString(const Unicode::String &string);
    void deleteChunkData(int length);
    template <class T> void insertChunkData(const T &object) { insertChunkData(&object, static_cast<int>(sizeof(object))); }

    // navigation
    void allowNonlinearFunctions() { m_nonlinear = true; }
    void seekWithinChunk(int offset, SeekType seekType);
    void goToTopOfForm();
    Tag  getCurrentName() const { return getBlockName(m_stackDepth); }
    int  getCurrentLength() const { return getLength(m_stackDepth, 0); }
    bool isCurrentChunk() const;
    bool isCurrentForm() const;
    bool atEndOfForm() const;
    int  getNumberOfBlocksLeft() const;
    int  getChunkLengthTotal(int elementSize = 1) const;
    int  getChunkLengthLeft(int elementSize = 1) const;

    bool enterForm(Tag name, bool validateName, bool optional);
    bool enterForm(Tag name) { return enterForm(name, true, false); }
    bool enterForm() { return enterForm(0, false, false); }
    void exitForm(Tag name, bool mayNotBeAtEndOfForm = false);   // the name is not checked
    void exitForm(bool mayNotBeAtEndOfForm = false);
    bool enterChunk(Tag name, bool validateName, bool optional);
    bool enterChunk(Tag name) { return enterChunk(name, true, false); }
    bool enterChunk() { return enterChunk(0, false, false); }
    void exitChunk(Tag name, bool mayNotBeAtEndOfChunk = false); // the name is not checked
    void exitChunk(bool mayNotBeAtEndOfChunk = false);
    bool goForward(int count = 1, bool optional = false);
    bool seek(Tag name, BlockType blockType);
    bool seekForm(Tag name) { return seek(name, BT_form); }
    bool seekChunk(Tag name) { return seek(name, BT_chunk); }

    // reading inside a chunk (little-endian values; no bounds checks, like the original)
    void read_misc(void *destination, int length);
    bool        read_bool8() { int8_t i; read_misc(&i, 1); return i != 0; }
    int8_t      read_int8() { int8_t i; read_misc(&i, 1); return i; }
    int16_t     read_int16() { int16_t i; read_misc(&i, 2); return i; }
    int32_t     read_int32() { int32_t i; read_misc(&i, 4); return i; }
    uint8_t     read_uint8() { uint8_t i; read_misc(&i, 1); return i; }
    uint16_t    read_uint16() { uint16_t i; read_misc(&i, 2); return i; }
    uint32_t    read_uint32() { uint32_t i; read_misc(&i, 4); return i; }
    float       read_float() { float f; read_misc(&f, 4); return f; }
    void read_floatVector(float *xyz);
    void read_floatVectorArgb(float *argb);
    void read_floatTransform(float *matrix12);
    void read_floatQuaternion(float *wxyz);
    void read_floatVector(int count, float *array);
    void read_floatTransform(int count, float *array);
    void read_floatQuaternion(int count, float *array);
    void read_string(char *string, int maxLength);           // NUL terminated; maxLength is not checked
    char *read_string();                                     // new copy; release with sfFree
    void read_string(std::string &string);
    std::string read_stdstring();
    void read_string(Unicode::String &string);
    Unicode::String read_unicodeString();

    // state inspection used by tests / tools
    int  getStackDepth() const { return m_stackDepth; }
    int  getMaxStackDepth() const { return m_maxStackDepth; }
    const Stack &getStackEntry(int depth) const { return m_stack[depth]; }
    bool isInChunk() const { return m_inChunk; }
    bool isGrowable() const { return m_growable; }
    bool isNonlinear() const { return m_nonlinear; }
    bool ownsData() const { return m_ownsData; }
    int  getDataSize() const { return m_length; }

private:
    Iff(const Iff &);
    Iff &operator=(const Iff &);

    Tag  getFirstTag(int depth) const;
    int  getLength(int depth, int offset = 0) const;
    Tag  getSecondTag(int depth) const;
    Tag  getBlockName(int depth) const;
    void fatal(const char *string) const;
    void growStackAsNeeded();
    void adjustDataAsNeeded(int size);
    int  calculateRawDataSize() const;
    void initialiseBlank();
    static void checkLayout();

    char  *m_fileName;
    int    m_maxStackDepth;
    int    m_stackDepth;
    Stack *m_stack;
    int    m_length;
    byte  *m_data;
    bool   m_inChunk;
    bool   m_growable;
    bool   m_nonlinear;
    bool   m_ownsData;
};

#endif
