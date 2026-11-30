// AsynchronousLoaderSharedFile.h -- the asynchronous loader's file calls on the binary-bound sharedFile library (Iff, TreeFile, MemoryFile).
#ifndef SWG_SHAREDFILE_ASYNCHRONOUSLOADERSHAREDFILE_H
#define SWG_SHAREDFILE_ASYNCHRONOUSLOADERSHAREDFILE_H

#include "AsynchronousLoader.h"

namespace AsynchronousLoaderSharedFile
{
    const AsynchronousLoader::FileSystem &getFileSystem();
}

#endif
