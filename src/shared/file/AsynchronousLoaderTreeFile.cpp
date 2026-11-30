// AsynchronousLoaderTreeFile.cpp -- see AsynchronousLoaderTreeFile.h.
#include "AsynchronousLoaderTreeFile.h"
#include "TreeFile.h"   // this directory's TreeFile (the client's; a quoted include looks in the including file's directory first)
#include "Iff.h"        // this directory's Iff
#include "../sharedFile/ConfigSharedFile.h"
#include "../config/ConfigFile.h"
#include "TreeFileName.h"
#include "ParallelLoadingOptions.h"   // [ClientImprovements] parallelLoading

#include <deque>
#include <exception>
#include <memory>
#include <string>

namespace
{
    const Tag TAG_ASYN = TAG_STR("ASYN");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_NAME = TAG_STR("NAME");
    const Tag TAG_EXTN = TAG_STR("EXTN");
    const Tag TAG_LOAD = TAG_STR("LOAD");

    const TreeFile *s_files;

    // Iff::open(fileName, true) -- a missing file leaves the loader uninstalled; then FORM ASYN / FORM 0001 / NAME / EXTN / LOAD.  The
    // original's Iff calls are fatal on a malformed file; the client's Iff reports it, and the loader then stays uninstalled as well.
    bool readDataFile(const char *fileName, AsynchronousLoader::DataFile &dataFile)
    {
        if (!s_files)
            return false;
        std::vector<uint8_t> bytes;
        if (!s_files->open(fileName, bytes))
            return false;
        try
        {
            Iff iff(std::move(bytes));
            if (!iff.enterForm(TAG_ASYN) || !iff.enterForm(TAG_0001))
                return false;

            if (!iff.enterChunk(TAG_NAME))
                return false;
            dataFile.names.resize(iff.getChunkLengthTotal());
            if (!dataFile.names.empty())
                iff.read_bytes(dataFile.names.data(), dataFile.names.size());
            iff.exitChunk();

            if (!iff.enterChunk(TAG_EXTN))
                return false;
            for (size_t count = iff.getChunkLengthTotal() / 4; count > 0; --count)
                dataFile.extensionOffsets.push_back(iff.read_int32());
            iff.exitChunk();

            if (!iff.enterChunk(TAG_LOAD))
                return false;
            while (iff.getChunkLengthLeft() != 0)
            {
                const int32_t count = iff.read_int32();
                dataFile.fileRecordLists.push_back(std::vector<int>());
                std::vector<int> &offsets = dataFile.fileRecordLists.back();
                offsets.reserve(count > 0 ? static_cast<size_t>(count) : 0u);
                for (int32_t i = 0; i < count; ++i)
                    offsets.push_back(iff.read_int32());
            }
            iff.exitChunk();
            iff.exitForm();
            iff.exitForm();
        }
        catch (const std::exception &)
        {
            return false;
        }
        // every offset must lie inside the string pool (the original trusts the data)
        const int poolSize = static_cast<int>(dataFile.names.size());
        for (size_t i = 0; i < dataFile.extensionOffsets.size(); ++i)
            if (dataFile.extensionOffsets[i] < 0 || dataFile.extensionOffsets[i] >= poolSize)
                return false;
        for (size_t i = 0; i < dataFile.fileRecordLists.size(); ++i)
            for (size_t j = 0; j < dataFile.fileRecordLists[i].size(); ++j)
                if (dataFile.fileRecordLists[i][j] < 0 || dataFile.fileRecordLists[i][j] + 2 >= poolSize)
                    return false;
        return true;
    }

    // worker thread: the stored bytes of the file
    void *openFile(const char *fileName, int &bytes)
    {
        if (!s_files)
            return nullptr;
        std::unique_ptr<TreeFile::CachedFile> file(new TreeFile::CachedFile);
        if (!s_files->readCachedFile(fileName, *file))
            return nullptr;
        bytes = file->getStoredLength();
        // faster loading (an improvement): a worker inflates the file now, the main thread's open after the hand over takes the result; nothing on
        // the v1.0 path (the TreeFile has no parallel loading)
        s_files->expandAhead(*file);
        return file.release();
    }

    int getFileBytes(const void *file) { return static_cast<const TreeFile::CachedFile *>(file)->getStoredLength(); }

    void addCachedFile(const char *fileName, void *file)
    {
        std::unique_ptr<TreeFile::CachedFile> owned(static_cast<TreeFile::CachedFile *>(file));
        if (s_files)
            s_files->addCachedFile(fileName, std::move(owned));
    }

    void clearCachedFiles()
    {
        if (s_files)
            s_files->clearCachedFiles();
    }

    void destroyFile(void *file) { delete static_cast<TreeFile::CachedFile *>(file); }

    void fixUpFileName(const char *fileName, char *outName) { TreeFileName::fixUp(outName, fileName); }

    const AsynchronousLoader::FileSystem s_fileSystem = { &readDataFile, &openFile, &getFileBytes, &addCachedFile, &clearCachedFiles, &destroyFile, &fixUpFileName };

    // the [SharedFile] keys through the client's ConfigFile (ConfigFile::getKey*)
    class ConfigSource : public SharedFileConfig::Source
    {
    public:
        explicit ConfigSource(const ConfigFile &config) : m_config(config) {}
        int getKeyInt(const char *section, const char *key, int index, int defaultValue) const override
        {
            return m_config.getKeyInt(section, key, index, defaultValue);
        }
        bool getKeyBool(const char *section, const char *key, int index, bool defaultValue) const override
        {
            return m_config.getKeyBool(section, key, index, defaultValue);
        }
        const char *getKeyString(const char *section, const char *key, int index, const char *defaultValue) const override
        {
            if (index >= m_config.getKeyCount(section, key))
                return defaultValue;
            m_strings.push_back(m_config.getKeyString(section, key, index, std::string()));
            return m_strings.back().c_str();
        }
    private:
        const ConfigFile &m_config;
        mutable std::deque<std::string> m_strings;   // the returned strings live as long as the source (the preload list keeps pointers)
    };
    std::unique_ptr<ConfigSource> s_configSource;
}

void AsynchronousLoaderTreeFile::setTreeFile(const TreeFile *files) { s_files = files; }
const AsynchronousLoader::FileSystem &AsynchronousLoaderTreeFile::getFileSystem() { return s_fileSystem; }

void AsynchronousLoaderTreeFile::install(const TreeFile *files, const ConfigFile *config)
{
    // Not in the original: [ClientImprovements] parallelLoading (default on; parallelLoading=0 or enabled=0 keep the v1.0 TreeFile).
    // Here because the client hands its ConfigFile and its TreeFile to this install right after the archives are mounted, before any other thread reads.
    if (files && config)
        files->setParallelLoading(ParallelLoadingOptions::fromConfig(*config));
    setTreeFile(files);
    AsynchronousLoader::setFileSystem(&s_fileSystem);
    if (config)
    {
        s_configSource.reset(new ConfigSource(*config));
        SharedFileConfig::setSource(s_configSource.get());
    }
    else
        SharedFileConfig::setSource(nullptr);
    ConfigSharedFile::install();
}
