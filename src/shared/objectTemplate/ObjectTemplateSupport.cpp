// ObjectTemplateSupport.cpp -- see ObjectTemplateSupport.h.
#include "ObjectTemplateSupport.h"
#include "CrcString.h"
#include "Fatal.h"
#include "Random.h"
#include <algorithm>
#include <cstring>
#include <mutex>

namespace ObjectTemplateSupport
{
    namespace
    {
        FileOpener g_opener;
        std::vector<std::string> g_unimplemented;
        std::vector<std::string> g_problems;
        std::vector<std::string> g_missing;
        bool g_strict = false;
        RandomIntFunc g_random;
        std::mutex g_mutex;
    }

    // CrcString::normalize.  Delegates to the sharedFoundation implementation; the output is never longer than the input.
    std::string normalizeCrcString(const char *input)
    {
        if (!input) return std::string();
        std::vector<char> buffer(std::strlen(input) + 1);
        CrcString::normalize(buffer.data(), input);
        return std::string(buffer.data());
    }

    // CrcString::rawCrc in sharedFoundation; NULL -> 0
    uint32_t calculateCrc(const char *nullTerminated)
    {
        return CrcString::rawCrc(nullTerminated);
    }

    uint32_t normalizeAndCalculateCrc(const char *input)
    {
        return calculateCrc(normalizeCrcString(input).c_str());
    }

    void setFileOpener(const FileOpener &opener)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_opener = opener;
    }

    bool openFile(const std::string &logicalName, std::vector<uint8_t> &outBytes)
    {
        FileOpener copy;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            copy = g_opener;
        }
        if (!copy) return false;
        return copy(logicalName, outBytes);
    }

    void reportUnimplemented(const char *what)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const std::string s(what);
        if (std::find(g_unimplemented.begin(), g_unimplemented.end(), s) != g_unimplemented.end()) return;
        g_unimplemented.push_back(s);
        Warning("UNIMPLEMENTED: %s", what);
    }
    const std::vector<std::string> &unimplementedReports() { return g_unimplemented; }
    void clearUnimplementedReports()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_unimplemented.clear();
    }

    void setStrictLoad(bool enable) { g_strict = enable; }
    bool strictLoad() { return g_strict; }
    void reportLoadProblem(const std::string &text)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_problems.size() < 100000) g_problems.push_back(text);
    }
    const std::vector<std::string> &loadProblems() { return g_problems; }
    void clearLoadProblems()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_problems.clear();
    }

    static size_t g_benign = 0;
    void noteBenignPadding()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        ++g_benign;
    }
    size_t benignPaddingCount() { return g_benign; }

    void noteMissingParameter(const char *templateName, const char *parameter)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const std::string s = std::string(templateName ? templateName : "?") + ":" + (parameter ? parameter : "?");
        if (g_missing.size() < 10000 && std::find(g_missing.begin(), g_missing.end(), s) == g_missing.end())
            g_missing.push_back(s);
    }
    const std::vector<std::string> &missingParameters() { return g_missing; }
    void clearMissingParameters()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_missing.clear();
    }

    // ---- random numbers ----------------------------------------------------------------------------------------------
    // The original template parameters draw from the global sharedRandom generator (Random::random)
    //   IntegerParam::getRange  random % (max - min + 1) + min  (signed idiv)
    //   IntegerParam::getDieRoll  base + sum over numDice of (1 + random % dieSides)
    //   weighted lists (TemplateBase::getValue family)  roll = random % 100 + 1, then
    //                            roll -= weight[i] until roll < 1
    //   FloatParam::getRange  (float)((max - min) * (double)random * 4.656613e-10 + min)  (x87 53 bit)
    // The hook installed by setRandomInt (tests) replaces the generator; without it Random::random() is used directly, which means
    // sharedRandom must be installed (Random::install, SetupSharedRandom) exactly as in the original client.
    void setRandomInt(const RandomIntFunc &f)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_random = f;
    }
    int randomInt(int lo, int hi)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_random) return g_random(lo, hi);
        }
        if (!Random::isInstalled())
            Fatal("ObjectTemplateSupport::randomInt: sharedRandom is not installed");
        return Random::random() % (hi - lo + 1) + lo;
    }
    int randomRaw()
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_random) return g_random(0, 0x7fffffff);
        }
        if (!Random::isInstalled())
            Fatal("ObjectTemplateSupport::randomRaw: sharedRandom is not installed");
        return Random::random();
    }
}
