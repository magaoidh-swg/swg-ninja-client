// AsynchronousLoaderSharedFile.cpp -- see AsynchronousLoaderSharedFile.h.  The file calls the original loader makes directly.
#include "AsynchronousLoaderSharedFile.h"
#include "FileClasses.h"
#include "Iff.h"
#include "TreeFile.h"

namespace
{
    const Tag TAG_ASYN = 0x4153594eu;
    const Tag TAG_0001 = 0x30303031u;
    const Tag TAG_NAME = 0x4e414d45u;
    const Tag TAG_EXTN = 0x4558544eu;
    const Tag TAG_LOAD = 0x4c4f4144u;

    // Iff::open(fileName, true) and the three chunks
    bool readDataFile(const char *fileName, AsynchronousLoader::DataFile &dataFile)
    {
        Iff iff;
        if (!iff.open(fileName, true))
            return false;
        iff.enterForm(TAG_ASYN);
        iff.enterForm(TAG_0001);

        iff.enterChunk(TAG_NAME);
        {
            const int size = iff.getChunkLengthTotal(1);
            dataFile.names.resize(static_cast<size_t>(size));
            if (size)
                iff.read_misc(dataFile.names.data(), size);
        }
        iff.exitChunk(false);

        iff.enterChunk(TAG_EXTN);
        {
            int count = iff.getChunkLengthTotal(4);
            dataFile.extensionOffsets.reserve(static_cast<size_t>(count));
            while (count-- > 0)
                dataFile.extensionOffsets.push_back(iff.read_int32());
        }
        iff.exitChunk(false);

        iff.enterChunk(TAG_LOAD);
        while (iff.getChunkLengthLeft(1) != 0)
        {
            const int count = iff.read_int32();
            dataFile.fileRecordLists.push_back(std::vector<int>());
            std::vector<int> &offsets = dataFile.fileRecordLists.back();
            offsets.reserve(static_cast<size_t>(count));
            for (int i = 0; i < count; ++i)
                offsets.push_back(iff.read_int32());
        }
        iff.exitChunk(false);

        iff.exitForm(false);
        iff.exitForm(false);
        return true;
    }

    // TreeFile::open(name, PriorityLow, true); an uncompressed file is copied into a MemoryFile and closed
    void *openFile(const char *fileName, int &bytes)
    {
        AbstractFile *file = TreeFile::open(fileName, AbstractFile::PriorityLow, true);
        if (!file)
            return nullptr;
        if (file->isZlibCompressed())
        {
            bytes = file->getZlibCompressedLength();
            return file;
        }
        bytes = file->length();
        AbstractFile *const memoryFile = new MemoryFile(*file);
        delete file;
        return memoryFile;
    }

    int getFileBytes(const void *file)
    {
        AbstractFile *const f = const_cast<AbstractFile *>(static_cast<const AbstractFile *>(file));
        return f->isZlibCompressed() ? f->getZlibCompressedLength() : f->length();
    }

    void addCachedFile(const char *fileName, void *file) { TreeFile::addCachedFile(fileName, static_cast<AbstractFile *>(file)); }
    void clearCachedFiles() { TreeFile::clearCachedFiles(); }
    void destroyFile(void *file) { delete static_cast<AbstractFile *>(file); }
    void fixUpFileName(const char *fileName, char *outName) { TreeFile::fixUpFileName(fileName, outName); }

    const AsynchronousLoader::FileSystem s_fileSystem = { &readDataFile, &openFile, &getFileBytes, &addCachedFile, &clearCachedFiles, &destroyFile, &fixUpFileName };
}

const AsynchronousLoader::FileSystem &AsynchronousLoaderSharedFile::getFileSystem() { return s_fileSystem; }
