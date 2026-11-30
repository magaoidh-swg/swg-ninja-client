// ObjectTemplateSupport.h -- one-file adapters used by the object template system.
//
// NOTES
//   * CrcString normalisation (called from PersistentCrcString /
//     TemporaryCrcString::set when the "normalize" flag is true): back slashes become '/', runs of
//     slashes collapse to one, a leading slash and any '.' that directly follows a slash (or starts the string) are
//     dropped, every other character is lower-cased (tolower).
//   * CRC: MSB-first CRC-32, poly 0x04C11DB7, init 0xFFFFFFFF, final xor; NULL -> 0.
//     Implemented by Crc::calculate(const char*) in swg_shared_foundation.
//   * Interim contract: names and CRCs stay std::string + uint32_t behind
//     this single header. The normalise/CRC bodies delegate to the
//     sharedFoundation CrcString (swg_shared_foundation_core); the value types (CrcStringValue in place of
//     ConstCharCrcString) are still the interim ones.
//   * FileOpener: the original reads files through the global TreeFile; the recon TreeFile is an object, so the
//     owner of the VFS registers an opener here (see tests/objectTemplate for the InstallVfs based one).
//   * UNIMPLEMENTED registry: every behaviour that is intentionally not reconstructed in this library is reported through
//     Warning("UNIMPLEMENTED: ...") (sharedFoundation) and is recorded here so tests/tools can list them.
#ifndef SWG_SHARED_OBJECTTEMPLATE_SUPPORT_H
#define SWG_SHARED_OBJECTTEMPLATE_SUPPORT_H

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ObjectTemplateSupport
{
    // ---- CRC string adapter -------------------------------------------------------------------------------------
    std::string normalizeCrcString(const char *input);          // CrcString::normalize
    uint32_t    calculateCrc(const char *nullTerminated);
    uint32_t    normalizeAndCalculateCrc(const char *input);    // TemporaryCrcString(s, true).getCrc()

    // Result of CrcStringTable::lookUp: ConstCharCrcString (empty string, crc 0 when not found).
    struct CrcStringValue
    {
        std::string text;
        uint32_t    crc = 0;
        bool isEmpty() const { return text.empty(); }
    };

    // ---- file access ---------------------------------------------------------------------------------------------
    typedef std::function<bool(const std::string &logicalName, std::vector<uint8_t> &outBytes)> FileOpener;
    void setFileOpener(const FileOpener &opener);
    bool openFile(const std::string &logicalName, std::vector<uint8_t> &outBytes);

    // ---- UNIMPLEMENTED registry ---------------------------------------------------------------------------------
    // Logs "UNIMPLEMENTED: <what>" (once per distinct text) and remembers it.
    void reportUnimplemented(const char *what);
    const std::vector<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // ---- load diagnostics (strict mode used by the census tests) -------------------------------------------------
    // The original silently skips unknown parameter names and ignores unread bytes in a parameter chunk
    // (Iff::exitChunk(true)). In strict mode those conditions are recorded instead so tests can fail on them.
    void setStrictLoad(bool enable);
    bool strictLoad();
    void reportLoadProblem(const std::string &text);
    const std::vector<std::string> &loadProblems();
    void clearLoadProblems();

    // strict mode only: number of parameter chunks that carried nothing but trailing zero padding
    void noteBenignPadding();
    size_t benignPaddingCount();

    // ---- missing template parameters ------------------------------------------------------------------------------
    // The generated accessors fall back to the base template; if there is none the original dereferences a null
    // pointer (DEBUG_FATAL in debug builds). The recon returns a default and records "<template>:<parameter>" once.
    void noteMissingParameter(const char *templateName, const char *parameter);
    const std::vector<std::string> &missingParameters();
    void clearMissingParameters();

    // ---- random numbers used by the parameters (global sharedRandom; replaceable for deterministic tests) ---------
    // randomInt(lo, hi) = Random::random % (hi - lo + 1) + lo (the shape of IntegerParam::getRange and, with (1, 100)
    // the weighted-list roll); randomRaw = Random::random (FloatParam::getRange).  The hook, when set, answers both
    // (randomRaw asks it for the range 0 .. 0x7fffffff).
    typedef std::function<int(int lo, int hi)> RandomIntFunc;
    void setRandomInt(const RandomIntFunc &f);
    int  randomInt(int lo, int hi);
    int  randomRaw();
}

#endif
