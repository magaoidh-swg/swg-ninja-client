// Iff.h -- reader for SOE's IFF container.
#ifndef SWG_FILE_IFF_H
#define SWG_FILE_IFF_H

#include "Tag.h"
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <string>
#include <vector>

class Iff
{
public:
    Iff() : pos_(0) {}
    explicit Iff(std::vector<uint8_t> data) : data_(std::move(data)), pos_(0) { begin(); }

    void setData(std::vector<uint8_t> data) { data_ = std::move(data); begin(); }
    bool isIff() const { return data_.size() >= 12 && Iff::tagAt(0) == TAG_FORM; }
    const std::vector<uint8_t> &getData() const { return data_; }   // the whole file image (appearance templates re-parse their FORM from it)

    // --- navigation ---
    bool atEndOfForm() const;                    // no more children in current form (or top level)
    Tag  getCurrentName() const;                 // tag of next child (form: its FORM type); throws if at end
    bool isCurrentForm() const;                  // next child is a FORM/CAT/LIST
    bool isCurrentChunk() const { return !atEndOfForm() && !isCurrentForm(); }
    bool enterForm();                            // enter next child, which must be a FORM
    bool enterForm(Tag name);                    // enter next child only if FORM of this type; else false (no move)
    void exitForm();                             // leave current form, skipping any unread children
    bool enterChunk();
    bool enterChunk(Tag name);
    void exitChunk();
    size_t getChunkLengthTotal() const;
    size_t getChunkLengthLeft() const;
    size_t getNumberOfBlocksLeft() const;        // children left in current form

    // --- reading inside a chunk (little-endian) ---
    int8_t   read_int8();   uint8_t  read_uint8();
    int16_t  read_int16();  uint16_t read_uint16();
    int32_t  read_int32();  uint32_t read_uint32();
    float    read_float();
    bool     read_bool() { return read_uint8() != 0; }
    std::string read_string();                   // NUL-terminated
    void     read_bytes(void *dst, size_t n);

private:
    struct Frame { size_t start, end, cursor; bool isForm; };  // payload range
    void begin();
    uint32_t tagAt(size_t off) const;
    uint32_t sizeAt(size_t off) const;
    void need(size_t n) const;

    std::vector<uint8_t> data_;
    size_t pos_;
    std::vector<Frame> stack_;   // stack_[0] is the implicit top level (whole file)
};

#endif
