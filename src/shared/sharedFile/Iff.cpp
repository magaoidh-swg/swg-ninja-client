// Iff.cpp -- see Iff.h.
#include "Iff.h"
#include "ConfigSharedFile.h"
#include "CrcString.h"
#include "Fatal.h"
#include "Os.h"
#include "TreeFile.h"
#include <cstdlib>
#include <cstring>
#include <intrin.h>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

SWG_ORIGINAL_LAYOUT(sizeof(Iff) == 0x1c, "Iff is 0x1c bytes");
SWG_ORIGINAL_LAYOUT(sizeof(Iff::Stack) == 0xc, "Iff::Stack is 0xc bytes");

// field offsets of the original object
void Iff::checkLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_fileName) == 0x00, "Iff::fileName");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_maxStackDepth) == 0x04, "Iff::maxStackDepth");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_stackDepth) == 0x08, "Iff::stackDepth");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_stack) == 0x0c, "Iff::stack");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_length) == 0x10, "Iff::length");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_data) == 0x14, "Iff::data");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_inChunk) == 0x18, "Iff::inChunk");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_growable) == 0x19, "Iff::growable");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_nonlinear) == 0x1a, "Iff::nonlinear");
    SWG_ORIGINAL_LAYOUT(offsetof(Iff, m_ownsData) == 0x1b, "Iff::ownsData");
}

namespace
{
    const Tag TAG_FORM_VALUE = 0x464f524du;   // 'FORM'

    inline uint32_t swap32(uint32_t v) { return _byteswap_ulong(v); }

    // read one big-endian dword, advancing the cursor; false when fewer than 4 bytes are left
    bool readBigEndianUint32(const byte *&cursor, int &remaining, uint32_t &value)
    {
        if (remaining < 4)
            return false;
        uint32_t raw;
        std::memcpy(&raw, cursor, 4);
        cursor += 4;
        remaining -= 4;
        value = swap32(raw);
        return true;
    }

    // every block's size must be non-negative and fit in what is left; FORMs are checked recursively
    bool validateStructureImpl(const byte *cursor, int remaining)
    {
        for (;;)
        {
            if (remaining < 1)
                return true;
            uint32_t tag, size;
            if (!readBigEndianUint32(cursor, remaining, tag))
                return false;
            if (!readBigEndianUint32(cursor, remaining, size))
                return false;
            if (static_cast<int>(size) < 0 || remaining < static_cast<int>(size))
                return false;
            if (tag == TAG_FORM_VALUE && !validateStructureImpl(cursor + 4, static_cast<int>(size) - 4))
                return false;
            remaining -= static_cast<int>(size);
            cursor += size;
        }
    }

    // _isprint of the original: mask 0x157 on the C-locale ctype table (alnum | punct | blank), so a tab counts
    bool isDisplayable(unsigned char c)
    {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0x21 && c <= 0x2f) ||
               (c >= 0x3a && c <= 0x40) || (c >= 0x5b && c <= 0x60) || (c >= 0x7b && c <= 0x7e) || c == ' ' || c == '\t';
    }
}

void Iff::install() {}

bool Iff::validateStructure(const byte *data, int length) { return validateStructureImpl(data, length); }

bool Iff::isValid(const char *fileName)
{
    AbstractFile *file = TreeFile::open(fileName, AbstractFile::PriorityData, true);
    if (!file)
        return false;
    const int size = file->length();
    byte *data = file->readEntireFileAndClose();
    delete file;
    const bool result = validateStructure(data, size);
    sfFree(data);
    return result;
}

// the shared tail of the three allocating constructors: 64 stack entries (768 bytes), all zero
void Iff::initialiseBlank()
{
    m_fileName = nullptr;
    m_maxStackDepth = 64;
    m_stackDepth = 0;
    m_stack = static_cast<Stack *>(sfAlloc(768));
    m_length = 0;
    m_data = nullptr;
    m_inChunk = false;
    m_growable = false;
    m_nonlinear = false;
    m_ownsData = true;
    std::memset(m_stack, 0, 768);
}

Iff::Iff() { initialiseBlank(); }

Iff::Iff(int newDataSize, const byte *newData, bool iffOwnsData)
{
    m_fileName = nullptr;
    m_maxStackDepth = 64;
    m_stackDepth = 0;
    m_stack = static_cast<Stack *>(sfAlloc(768));
    m_length = newDataSize;
    m_data = const_cast<byte *>(newData);
    m_ownsData = iffOwnsData;
    m_inChunk = false;
    m_growable = false;
    m_nonlinear = false;
    std::memset(m_stack, 0, 768);
    m_stack[0].start = 0;
    m_stack[0].used = 0;
    m_stack[0].length = calculateRawDataSize();
}

Iff::Iff(const char *fileName, bool optional)
{
    initialiseBlank();
    open(fileName, optional);
}

// a writable Iff of initialSize bytes
Iff::Iff(int initialSize, bool growable, bool clearDataBuffer)
{
    m_fileName = nullptr;
    m_maxStackDepth = 64;
    m_stackDepth = 0;
    m_stack = static_cast<Stack *>(sfAlloc(768));
    m_length = initialSize;
    m_data = static_cast<byte *>(sfAlloc(static_cast<size_t>(initialSize)));
    m_growable = growable;
    m_inChunk = false;
    m_nonlinear = false;
    m_ownsData = true;
    std::memset(m_stack, 0, 768);
    if (clearDataBuffer)
        std::memset(m_data, 0, static_cast<size_t>(m_length));
}

Iff::~Iff()
{
    close();
    sfFree(m_stack);
}

// walk the top-level blocks of the raw data (tag, big-endian size, payload) and sum them
int Iff::calculateRawDataSize() const
{
    if (!m_data)
        return 0;
    int offset = 0;
    for (;;)
    {
        uint32_t rawSize;
        std::memcpy(&rawSize, m_data + offset + 4, 4);
        const int blockSize = static_cast<int>(swap32(rawSize)) + 8;
        offset += blockSize;
        if (m_length <= offset || blockSize == 0)
            return offset;
    }
}

// release the name and (if owned) the data; the stack is emptied
void Iff::close()
{
    sfFree(m_fileName);
    m_fileName = nullptr;
    if (m_ownsData)
        sfFree(m_data);
    m_data = nullptr;
    m_stackDepth = 0;
}

// open through the TreeFile (priority Data); the name is remembered
bool Iff::open(const char *fileName, bool optional)
{
    AbstractFile *file = TreeFile::open(fileName, AbstractFile::PriorityData, optional);
    if (!file)
        return false;
    open(*file, fileName);
    delete file;
    m_fileName = sfDuplicateString(fileName);
    return true;
}

void Iff::open(AbstractFile &file) { open(file, nullptr); }

// take the file's bytes; with validateIff on, a structurally broken file is fatal
void Iff::open(AbstractFile &file, const char *fileName)
{
    close();
    m_length = file.length();
    m_data = file.readEntireFileAndClose();
    if (ConfigSharedFile::getValidateIff())
    {
        if (!validateStructure(m_data, m_length))
        {
            const char *name = fileName ? fileName : "null";
            const unsigned int crc = CrcString::rawCrc(m_data, m_length);
            Fatal("File corruption detected! Iff::isValid failed for %s (size=%d, crc=%08X). Please try a \"Full Scan\" from the LaunchPad.", name, m_length, crc);
        }
    }
    m_stack[0].start = 0;
    m_stack[0].length = m_length;
    m_stack[0].used = 0;
}

// write the raw data to disk; fatal on failure unless optional
bool Iff::write(const char *fileName, bool optional)
{
    sfFree(m_fileName);
    m_fileName = sfDuplicateString(fileName);
    const bool ok = Os::writeFile(m_fileName, m_data, m_stack[0].length);
    if (!ok && !optional)
        Fatal("file write failed for %s", m_fileName);
    return ok;
}

void Iff::fatal(const char *string) const
{
    char location[1024];
    formatLocation(location, sizeof(location));
    Fatal("%s: %s", location, string);
}

// "<file name>/<TAG>/<TAG>/..." (four printable characters per tag, '?' otherwise); "****" filler if it does not fit
void Iff::formatLocation(char *buffer, int bufferLength) const
{
    const int nameLength = m_fileName ? static_cast<int>(std::strlen(m_fileName)) : 0;
    if (m_stackDepth * 5 + 2 + nameLength > bufferLength)
    {
        for (int i = 0; i < bufferLength - 1; ++i)
            buffer[i] = '*';
        buffer[bufferLength - 1] = '\0';
        return;
    }
    char *out = buffer;
    if (m_fileName)
    {
        std::strcpy(buffer, m_fileName);
        buffer[nameLength] = '/';
        out = buffer + nameLength + 1;
    }
    for (int depth = 0; depth < m_stackDepth;)
    {
        const Tag tag = getBlockName(depth);
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char c = static_cast<unsigned char>(tag >> (24 - 8 * i));
            out[i] = isDisplayable(c) ? static_cast<char>(c) : '?';
        }
        out[4] = '\0';
        ++depth;
        char *next = out + 4;
        if (depth < m_stackDepth)
        {
            *next = '/';
            next = out + 5;
        }
        out = next;
    }
    *out = '\0';
}

Tag Iff::getFirstTag(int depth) const
{
    const Stack &entry = m_stack[depth];
    uint32_t raw;
    std::memcpy(&raw, m_data + entry.start + entry.used, 4);
    return swap32(raw);
}

// the big-endian size field of the block at cursor + offset
int Iff::getLength(int depth, int offset) const
{
    const Stack &entry = m_stack[depth];
    uint32_t raw;
    std::memcpy(&raw, m_data + entry.start + entry.used + offset + 4, 4);
    return static_cast<int>(swap32(raw));
}

Tag Iff::getSecondTag(int depth) const
{
    const Stack &entry = m_stack[depth];
    uint32_t raw;
    std::memcpy(&raw, m_data + entry.start + entry.used + 8, 4);
    return swap32(raw);
}

// the FORM's type for a form, the chunk's tag for a chunk
Tag Iff::getBlockName(int depth) const
{
    const Tag first = getFirstTag(depth);
    if (first == TAG_FORM_VALUE)
        return getSecondTag(depth);
    return first;
}

void Iff::growStackAsNeeded()
{
    if (m_stackDepth + 1 == m_maxStackDepth)
    {
        m_maxStackDepth += 16;
        Stack *newStack = static_cast<Stack *>(sfAlloc(static_cast<size_t>(m_maxStackDepth) * sizeof(Stack)));
        std::memcpy(newStack, m_stack, static_cast<size_t>(m_stackDepth + 1) * sizeof(Stack));
        sfFree(m_stack);
        m_stack = newStack;
    }
}

// open (size > 0) or close (size <= 0) a gap of |size| bytes at the cursor, growing the buffer by doubling, and
// patch the size fields of every enclosing block
void Iff::adjustDataAsNeeded(int size)
{
    const int newSize = m_stack[0].length + size;
    if (m_length < newSize)
    {
        if (m_length < 1)
            m_length = 1;
        int newLength = m_length;
        do
            newLength *= 2;
        while (newLength < newSize);
        byte *newData = static_cast<byte *>(sfAlloc(static_cast<size_t>(newLength)));
        std::memcpy(newData, m_data, static_cast<size_t>(m_stack[0].length));
        sfFree(m_data);
        m_data = newData;
        m_length = newLength;
    }

    const Stack &current = m_stack[m_stackDepth];
    const int position = current.used + current.start;
    int tail = m_stack[0].length - position;
    byte *source, *destination;
    if (size < 1)
    {
        tail += size;
        source = m_data + position - size;
        destination = m_data + position;
    }
    else
    {
        source = m_data + position;
        destination = source + size;
    }
    std::memmove(destination, source, static_cast<size_t>(tail));

    for (int i = 0; i <= m_stackDepth; ++i)
    {
        m_stack[i].length += size;
        if (i != 0)
        {
            if (i == m_stackDepth && m_inChunk)
            {
                const uint32_t value = swap32(static_cast<uint32_t>(m_stack[i].length));
                std::memcpy(m_data + m_stack[i].start - 4, &value, 4);
            }
            else
            {
                const uint32_t value = swap32(static_cast<uint32_t>(m_stack[i].length + 4));
                std::memcpy(m_data + m_stack[i].start - 8, &value, 4);
            }
        }
    }
}

void Iff::insertIff(const Iff *iff)
{
    adjustDataAsNeeded(iff->m_stack[0].length);
    const int count = iff->m_stack[0].length;
    std::memcpy(m_data + m_stack[m_stackDepth].used + m_stack[m_stackDepth].start, iff->m_data, static_cast<size_t>(count));
    m_stack[m_stackDepth].used += count;
}

// FORM, size 4, form type -- optionally entered
void Iff::insertForm(Tag name, bool shouldEnterForm)
{
    adjustDataAsNeeded(12);
    byte *position = m_data + m_stack[m_stackDepth].used + m_stack[m_stackDepth].start;
    const uint32_t values[3] = { swap32(TAG_FORM_VALUE), swap32(4), swap32(name) };
    std::memcpy(position, values, 12);
    if (shouldEnterForm)
        enterForm(0, false, false);
}

// tag, size 0 -- optionally entered
void Iff::insertChunk(Tag name, bool shouldEnterChunk)
{
    adjustDataAsNeeded(8);
    byte *position = m_data + m_stack[m_stackDepth].used + m_stack[m_stackDepth].start;
    const uint32_t values[2] = { swap32(name), 0 };
    std::memcpy(position, values, 8);
    if (shouldEnterChunk)
        enterChunk(0, false, false);
}

void Iff::insertChunkData(const void *data, int length)
{
    if (length != 0)
    {
        adjustDataAsNeeded(length);
        std::memcpy(m_data + m_stack[m_stackDepth].start + m_stack[m_stackDepth].used, data, static_cast<size_t>(length));
        m_stack[m_stackDepth].used += length;
    }
}

// float after float, in memory order
void Iff::insertChunkFloatVector(const float *xyz) { for (int i = 0; i < 3; ++i) insertChunkData(xyz + i, 4); }
void Iff::insertChunkFloatVectorArgb(const float *argb) { for (int i = 0; i < 4; ++i) insertChunkData(argb + i, 4); }
void Iff::insertChunkFloatTransform(const float *matrix12) { for (int i = 0; i < 12; ++i) insertChunkData(matrix12 + i, 4); }
void Iff::insertChunkFloatQuaternion(const float *wxyz) { for (int i = 0; i < 4; ++i) insertChunkData(wxyz + i, 4); }

// the string including its terminator
void Iff::insertChunkString(const char *string) { insertChunkData(string, static_cast<int>(std::strlen(string)) + 1); }

// a 32-bit character count followed by the UTF-16 characters (no terminator)
void Iff::insertChunkString(const Unicode::String &string)
{
    const int count = static_cast<int>(string.size());
    insertChunkData(&count, 4);
    insertChunkData(string.data(), count * 2);
}

void Iff::deleteChunkData(int length) { adjustDataAsNeeded(-length); }

void Iff::seekWithinChunk(int offset, SeekType seekType)
{
    Stack &current = m_stack[m_stackDepth];
    if (seekType == ST_begin)
        current.used = offset;
    else if (seekType == ST_current)
        current.used += offset;
    else if (seekType == ST_end)
        current.used = current.length + offset;
}

void Iff::goToTopOfForm() { m_stack[m_stackDepth].used = 0; }

bool Iff::atEndOfForm() const { return m_stack[m_stackDepth].used == m_stack[m_stackDepth].length; }

int Iff::getNumberOfBlocksLeft() const
{
    int count = 0;
    int offset = 0;
    const Stack &current = m_stack[m_stackDepth];
    if (current.used < current.length)
    {
        do
        {
            ++count;
            offset += getLength(m_stackDepth, offset) + 8;
        } while (current.used + offset < current.length);
    }
    return count;
}

bool Iff::isCurrentChunk() const { return getFirstTag(m_stackDepth) != TAG_FORM_VALUE; }
bool Iff::isCurrentForm() const { return getFirstTag(m_stackDepth) == TAG_FORM_VALUE; }

bool Iff::enterForm(Tag name, bool validateName, bool)
{
    if (m_inChunk || atEndOfForm() || !isCurrentForm())
        return false;
    if (validateName && getSecondTag(m_stackDepth) != name)
        return false;
    growStackAsNeeded();
    Stack &parent = m_stack[m_stackDepth];
    Stack &child = m_stack[m_stackDepth + 1];
    child.start = parent.used + parent.start + 12;
    child.length = getLength(m_stackDepth, 0) - 4;
    child.used = 0;
    ++m_stackDepth;
    return true;
}

void Iff::exitForm(Tag, bool mayNotBeAtEndOfForm) { exitForm(mayNotBeAtEndOfForm); }

void Iff::exitForm(bool)
{
    m_stack[m_stackDepth - 1].used += m_stack[m_stackDepth].length + 12;
    --m_stackDepth;
}

bool Iff::enterChunk(Tag name, bool validateName, bool)
{
    if (m_inChunk || atEndOfForm() || !isCurrentChunk())
        return false;
    if (validateName && getFirstTag(m_stackDepth) != name)
        return false;
    growStackAsNeeded();
    Stack &parent = m_stack[m_stackDepth];
    Stack &child = m_stack[m_stackDepth + 1];
    child.start = parent.used + parent.start + 8;
    child.length = getLength(m_stackDepth, 0);
    child.used = 0;
    ++m_stackDepth;
    m_inChunk = true;
    return true;
}

void Iff::exitChunk(Tag, bool mayNotBeAtEndOfChunk) { exitChunk(mayNotBeAtEndOfChunk); }

void Iff::exitChunk(bool)
{
    m_inChunk = false;
    m_stack[m_stackDepth - 1].used += m_stack[m_stackDepth].length + 8;
    --m_stackDepth;
}

// step over `count` blocks; false (without finishing) when the end of the form is reached first
bool Iff::goForward(int count, bool)
{
    while (count != 0)
    {
        if (atEndOfForm())
            return false;
        m_stack[m_stackDepth].used += getLength(m_stackDepth, 0) + 8;
        --count;
    }
    return true;
}

// advance to the next block called `name` (of the wanted kind); stays on it
bool Iff::seek(Tag name, BlockType blockType)
{
    while (!atEndOfForm())
    {
        if (getBlockName(m_stackDepth) == name)
        {
            if (blockType == BT_either)
                return true;
            if (blockType == BT_form)
            {
                if (isCurrentForm())
                    return true;
            }
            else if (blockType == BT_chunk)
            {
                if (isCurrentChunk())
                    return true;
            }
        }
        m_stack[m_stackDepth].used += getLength(m_stackDepth, 0) + 8;
    }
    return false;
}

int Iff::getChunkLengthTotal(int elementSize) const { return m_stack[m_stackDepth].length / elementSize; }
int Iff::getChunkLengthLeft(int elementSize) const { return (m_stack[m_stackDepth].length - m_stack[m_stackDepth].used) / elementSize; }

void Iff::read_misc(void *destination, int length)
{
    Stack &current = m_stack[m_stackDepth];
    std::memcpy(destination, m_data + current.start + current.used, static_cast<size_t>(length));
    current.used += length;
}

// The original loads each float with fld and stores it with fstp (x87), which turns a
// signaling NaN into a quiet NaN; the other bit patterns survive unchanged.  read_floatTransform copies raw dwords.
static void loadFloatThroughX87(Iff &iff, float *destination)
{
    uint32_t bits;
    iff.read_misc(&bits, 4);
    if ((bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0)
        bits |= 0x00400000u;
    std::memcpy(destination, &bits, 4);
}
void Iff::read_floatVector(float *xyz) { for (int i = 0; i < 3; ++i) loadFloatThroughX87(*this, xyz + i); }
void Iff::read_floatVectorArgb(float *argb) { for (int i = 0; i < 4; ++i) loadFloatThroughX87(*this, argb + i); }
void Iff::read_floatTransform(float *matrix12) { for (int i = 0; i < 12; ++i) read_misc(matrix12 + i, 4); }
void Iff::read_floatQuaternion(float *wxyz) { for (int i = 0; i < 4; ++i) loadFloatThroughX87(*this, wxyz + i); }

void Iff::read_floatVector(int count, float *array) { for (int i = 0; i < count * 3; ++i) read_misc(array + i, 4); }
void Iff::read_floatTransform(int count, float *array) { for (int i = 0; i < count * 12; ++i) read_misc(array + i, 4); }
void Iff::read_floatQuaternion(int count, float *array) { for (int i = 0; i < count * 4; ++i) read_misc(array + i, 4); }

// copy up to and including the terminator
void Iff::read_string(char *string, int)
{
    Stack &current = m_stack[m_stackDepth];
    const char *source = reinterpret_cast<const char *>(m_data + current.start + current.used);
    while (*source)
    {
        *string++ = *source++;
        ++current.used;
    }
    ++current.used;
    *string = '\0';
}

// the terminator is searched only inside the chunk; the returned copy has strlen + 1 bytes
char *Iff::read_string()
{
    Stack &current = m_stack[m_stackDepth];
    const int remaining = current.length - current.used;
    const char *source = reinterpret_cast<const char *>(m_data + current.start + current.used);
    int length = 0;
    while (length < remaining && source[length] != '\0')
        ++length;
    char *copy = static_cast<char *>(sfAlloc(static_cast<size_t>(length) + 1));
    std::memcpy(copy, source, static_cast<size_t>(length) + 1);
    current.used += length + 1;
    return copy;
}

void Iff::read_string(std::string &string)
{
    Stack &current = m_stack[m_stackDepth];
    const int remaining = current.length - current.used;
    const char *source = reinterpret_cast<const char *>(m_data + current.start + current.used);
    int length = 0;
    while (length < remaining && source[length] != '\0')
        ++length;
    current.used += length + 1;
    string.assign(source, static_cast<size_t>(length));
}

std::string Iff::read_stdstring()
{
    std::string result;
    read_string(result);
    return result;
}

// 32-bit character count, then the characters
void Iff::read_string(Unicode::String &string)
{
    int count;
    read_misc(&count, 4);
    Unicode::String result;
    result.resize(static_cast<size_t>(count));
    if (count > 0)
        read_misc(&result[0], count * 2);
    string = result;
}

Unicode::String Iff::read_unicodeString()
{
    Unicode::String result;
    read_string(result);
    return result;
}
