// AsynchronousLoaderTreeFile.h -- the asynchronous loader (src/shared/sharedFile/asynchronousLoader) on the client's TreeFile (this directory).
#ifndef SWG_FILE_ASYNCHRONOUSLOADERTREEFILE_H
#define SWG_FILE_ASYNCHRONOUSLOADERTREEFILE_H

#include "AsynchronousLoader.h"

class ConfigFile;
class TreeFile;

namespace AsynchronousLoaderTreeFile
{
    // binds the loader's file calls to `files` (kept by pointer) and installs ConfigSharedFile from `config` (null: every key takes its default)
    void install(const TreeFile *files, const ConfigFile *config);
    // the binding alone (tests): AsynchronousLoader::setFileSystem(&getFileSystem()) after setTreeFile
    void setTreeFile(const TreeFile *files);
    const AsynchronousLoader::FileSystem &getFileSystem();
}

#endif
