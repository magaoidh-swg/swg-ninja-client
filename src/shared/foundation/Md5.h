// Md5.h -- minimal MD5 (RFC 1321) used to verify TRE MD5 blocks.
#ifndef SWG_FOUNDATION_MD5_H
#define SWG_FOUNDATION_MD5_H
#include <cstdint>
#include <cstddef>
#include <string>

class Md5
{
public:
    Md5();
    void update(const void *data, size_t len);
    void finish(unsigned char out[16]);
    static void digest(const void *data, size_t len, unsigned char out[16]);
    static std::string toHex(const unsigned char d[16]);
private:
    void block(const unsigned char *p);
    uint32_t a_, b_, c_, d_;
    uint64_t total_;
    unsigned char buf_[64];
    size_t used_;
};
#endif
