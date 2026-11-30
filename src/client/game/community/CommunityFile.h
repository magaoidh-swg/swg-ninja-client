// CommunityFile.h -- the profile file helpers of the community managers (friend list, chat colours): what the original does through sharedFile's global
// TreeFile / Iff / FileNameUtils, on the plain disk files of the player's "profiles/<login>/..." directory.
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_COMMUNITYFILE_H
#define SWG_CLIENT_GAME_COMMUNITY_COMMUNITYFILE_H

#include "Fatal.h"
#include "Iff.h"
#include "IffWriter.h"
#include "Os.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace CommunityFile
{
    inline bool isReadable(const std::string &path)
    {
        if (path.empty())
            return false;
        FILE *fp = std::fopen(path.c_str(), "r");
        if (!fp)
            return false;
        std::fclose(fp);
        return true;
    }

    // Iff::isValid + Iff::open: false when the file cannot be read or its structure is not valid
    inline bool readValidIff(const std::string &path, std::vector<uint8_t> &bytes)
    {
        bytes.clear();
        if (path.empty())
            return false;
        FILE *fp = std::fopen(path.c_str(), "rb");
        if (!fp)
            return false;
        uint8_t buffer[4096];
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof(buffer), fp)) > 0)
            bytes.insert(bytes.end(), buffer, buffer + n);
        std::fclose(fp);
        return IffRead::isStructureValid(bytes.empty() ? nullptr : &bytes[0], bytes.size());
    }

    // Iff::write(fileName, false)
    inline void writeIff(const IffWriter &iff, const std::string &fileName)
    {
        if (!Os::writeFile(fileName.c_str(), iff.data().empty() ? nullptr : &iff.data()[0], static_cast<int>(iff.data().size())))
            Fatal("file write failed for %s", fileName.c_str());
    }
}

#endif
