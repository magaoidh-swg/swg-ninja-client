// Iff.cpp -- see Iff.h.
#include "Iff.h"
#include <cstring>

void Iff::begin()
{
    stack_.clear();
    Frame top;
    top.start = 0;
    top.end = data_.size();
    top.cursor = 0;
    top.isForm = true;
    stack_.push_back(top);
}

uint32_t Iff::tagAt(size_t off) const
{
    return ((uint32_t)data_[off] << 24) | ((uint32_t)data_[off + 1] << 16) | ((uint32_t)data_[off + 2] << 8) | data_[off + 3];
}
uint32_t Iff::sizeAt(size_t off) const { return tagAt(off); }  // big-endian uint32, same decoding

void Iff::need(size_t n) const
{
    if (stack_.empty() || stack_.back().cursor + n > stack_.back().end)
        throw std::runtime_error("Iff: read past end of chunk");
}

bool Iff::atEndOfForm() const { return stack_.empty() || stack_.back().cursor >= stack_.back().end; }

bool Iff::isCurrentForm() const
{
    if (atEndOfForm()) return false;
    uint32_t t = tagAt(stack_.back().cursor);
    return t == TAG_FORM || t == TAG_CAT || t == TAG_LIST;
}

Tag Iff::getCurrentName() const
{
    if (atEndOfForm()) throw std::runtime_error("Iff: at end of form");
    size_t c = stack_.back().cursor;
    return isCurrentForm() ? tagAt(c + 8) : tagAt(c);
}

bool Iff::enterForm()
{
    if (!isCurrentForm()) return false;
    Frame &f = stack_.back();
    size_t c = f.cursor;
    uint32_t sz = sizeAt(c + 4);
    if (sz < 4 || c + 8 + sz > f.end) throw std::runtime_error("Iff: corrupt form size");
    Frame n;
    n.start = c + 12;
    n.end = c + 8 + sz;
    n.cursor = n.start;
    n.isForm = true;
    stack_.push_back(n);
    return true;
}

bool Iff::enterForm(Tag name)
{
    if (!isCurrentForm() || getCurrentName() != name) return false;
    return enterForm();
}

void Iff::exitForm()
{
    if (stack_.size() < 2 || !stack_.back().isForm) throw std::runtime_error("Iff: exitForm outside form");
    size_t end = stack_.back().end;
    stack_.pop_back();
    stack_.back().cursor = end;
}

bool Iff::enterChunk()
{
    if (atEndOfForm() || isCurrentForm()) return false;
    Frame &f = stack_.back();
    size_t c = f.cursor;
    if (c + 8 > f.end) throw std::runtime_error("Iff: truncated chunk header");
    uint32_t sz = sizeAt(c + 4);
    if (c + 8 + sz > f.end) throw std::runtime_error("Iff: corrupt chunk size");
    Frame n;
    n.start = c + 8;
    n.end = c + 8 + sz;
    n.cursor = n.start;
    n.isForm = false;
    stack_.push_back(n);
    return true;
}

bool Iff::enterChunk(Tag name)
{
    if (atEndOfForm() || isCurrentForm() || getCurrentName() != name) return false;
    return enterChunk();
}

void Iff::exitChunk()
{
    if (stack_.size() < 2 || stack_.back().isForm) throw std::runtime_error("Iff: exitChunk outside chunk");
    size_t end = stack_.back().end;
    stack_.pop_back();
    stack_.back().cursor = end;
}

size_t Iff::getChunkLengthTotal() const { return stack_.back().end - stack_.back().start; }
size_t Iff::getChunkLengthLeft() const { return stack_.back().end - stack_.back().cursor; }

size_t Iff::getNumberOfBlocksLeft() const
{
    size_t n = 0, c = stack_.back().cursor, e = stack_.back().end;
    while (c + 8 <= e)
    {
        c += 8 + sizeAt(c + 4);
        ++n;
    }
    return n;
}

void Iff::read_bytes(void *dst, size_t n)
{
    need(n);
    std::memcpy(dst, &data_[stack_.back().cursor], n);
    stack_.back().cursor += n;
}

uint8_t  Iff::read_uint8()  { uint8_t v;  read_bytes(&v, 1); return v; }
int8_t   Iff::read_int8()   { return (int8_t)read_uint8(); }
uint16_t Iff::read_uint16() { unsigned char b[2]; read_bytes(b, 2); return (uint16_t)(b[0] | (b[1] << 8)); }
int16_t  Iff::read_int16()  { return (int16_t)read_uint16(); }
uint32_t Iff::read_uint32()
{
    unsigned char b[4];
    read_bytes(b, 4);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
int32_t Iff::read_int32() { return (int32_t)read_uint32(); }
float Iff::read_float() { uint32_t u = read_uint32(); float f; std::memcpy(&f, &u, 4); return f; }

std::string Iff::read_string()
{
    std::string s;
    for (;;)
    {
        char c = (char)read_uint8();
        if (!c) break;
        s += c;
    }
    return s;
}
