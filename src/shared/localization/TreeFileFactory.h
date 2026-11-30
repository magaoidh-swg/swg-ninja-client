// TreeFileFactory.h -- AbstractFileFactory implementations for the localization library.
//
// The original client hands LocalizationManager::install a factory that opens files through its TreeFile search path
// SetupSharedGame. Here
//   StfMemoryFile          an AbstractFile over a byte buffer
//   TreeFileFactory        resolves names through the reconstruction's TreeFile VFS (loose files first, then the TRE archives)
//   MemoryFileFactory      name -> bytes map (tests, tools)
#ifndef SWG_SHARED_LOCALIZATION_TREEFILEFACTORY_H
#define SWG_SHARED_LOCALIZATION_TREEFILEFACTORY_H

#include "AbstractFile.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class TreeFile;

// An AbstractFile (the program's one class, src/shared/sharedFile/abstractFile) over a byte buffer.  Not the bound sharedFile MemoryFile (which takes ownership of a
// heap buffer and is a different class) - hence the name.  read() is all-or-nothing as the .stf loader needs: it returns numberOfBytes when that many bytes are left, else
// 0 and consumes nothing.
class StfMemoryFile : public AbstractFile
{
public:
    StfMemoryFile(const uint8_t *data, size_t size) : AbstractFile(PriorityData), m_data(data, data + size), m_pos(0) {}
    explicit StfMemoryFile(const std::vector<uint8_t> &data) : AbstractFile(PriorityData), m_data(data), m_pos(0) {}
    virtual bool isOpen() const { return true; }
    virtual int  length() const { return static_cast<int>(m_data.size()); }
    virtual int  tell() const { return static_cast<int>(m_pos); }
    virtual bool seek(SeekType seekType, int offset);
    virtual int  read(void *destinationBuffer, int numberOfBytes);
    virtual int  write(int, const void *) { return 0; }
    virtual void close() {}
    size_t remaining() const { return m_data.size() - m_pos; }
    size_t position() const { return m_pos; }

private:
    std::vector<uint8_t> m_data;
    size_t m_pos;
};

class TreeFileFactory : public AbstractFileFactory
{
public:
    // `tree` must outlive the factory
    explicit TreeFileFactory(const TreeFile *tree) : m_tree(tree) {}
    virtual AbstractFile *createFile(const char *filename, const char *mode);

private:
    const TreeFile *m_tree;
};

class MemoryFileFactory : public AbstractFileFactory
{
public:
    void add(const std::string &name, const std::vector<uint8_t> &bytes) { m_files[name] = bytes; }
    virtual AbstractFile *createFile(const char *filename, const char *mode);
    size_t openCount() const { return m_openCount; }
    const std::vector<std::string> &openedNames() const { return m_opened; }

private:
    std::map<std::string, std::vector<uint8_t> > m_files;
    size_t m_openCount = 0;
    std::vector<std::string> m_opened;
};

#endif
