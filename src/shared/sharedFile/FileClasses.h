// FileClasses.h -- MemoryFile, ZlibFile and FileStreamerFile (the AbstractFile implementations behind TreeFile::open).
//
// MemoryFile  (vtable, sizeof 0x14)  +8 byte* data  +0xc int length  +0x10 int offset; always PriorityData (1)
//   install (MemoryBlockManager "MemoryFile::memoryBlockManager" shared, element 0x14; ExitChain "MemoryFile::remove")
//   operator new  delete  ctor(data, length)  ctor(AbstractFile&)  scalar dtor
//   dtor  isOpen  length  tell  seek  read  write (returns 0)
//   close (frees the data)  readEntireFileAndClose (hands the buffer over, no copy)
// ZlibFile  (vtable, sizeof 0x1c)  +8 int uncompressedLength  +0xc byte* compressedData  +0x10 int compressedLength
//             +0x14 bool ownsData  +0x18 MemoryFile* decompressed (created lazily by the first seek/read); always PriorityData
//   install ("ZlibFile::memoryBlockManager" element 0x1c)  operator new  delete  ctor
//   scalar dtor  dtor  isOpen  length  tell  seek  read
//   write (returns 0)  close  decompress  createMemoryFile  readEntireFileAndClose
//   isZlibCompressed (true)  getZlibCompressedLength  getZlibCompressedDataAndClose
// FileStreamerFile (vtable, sizeof 0x1c)  +8 FileStreamer::File* +0xc bool owner +0x10 int baseOffset +0x14 int length
//             +0x18 int offset
//   install ("FileStreamerFile::memoryBlockManager" element 0x1c)  operator new  delete
//   ctor(priority, File&) (owner, length = File::length)  ctor(priority, File&, baseOffset, length) (not owner)
//   scalar dtor  dtor  isOpen  length  tell  seek  read
//   write (returns 0)  flush  close
#ifndef SWG_SHAREDFILE_FILECLASSES_H
#define SWG_SHAREDFILE_FILECLASSES_H

#include "AbstractFile.h"
#include "SharedFileSupport.h"
#include "FileStreamer.h"

class MemoryFile : public AbstractFile
{
public:
    static void install();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);
    MemoryFile(unsigned char *data, int length);                         // takes ownership of data
    explicit MemoryFile(AbstractFile &file);                             // takes the file's buffer via readEntireFileAndClose
    virtual ~MemoryFile();
    virtual bool isOpen() const;
    virtual int  length() const;
    virtual int  tell() const;
    virtual bool seek(SeekType seekType, int offset);
    virtual int  read(void *destinationBuffer, int numberOfBytes);
    virtual int  write(int numberOfBytes, const void *sourceBuffer);
    virtual void close();
    virtual unsigned char *readEntireFileAndClose();
private:
    static void remove();
    unsigned char *m_data;
    int            m_length;
    int            m_offset;
};

class ZlibFile : public AbstractFile
{
public:
    static void install();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);
    ZlibFile(int uncompressedLength, unsigned char *compressedData, int compressedLength, bool ownsData);
    virtual ~ZlibFile();
    virtual bool isOpen() const;
    virtual int  length() const;
    virtual int  tell() const;
    virtual bool seek(SeekType seekType, int offset);
    virtual int  read(void *destinationBuffer, int numberOfBytes);
    virtual int  write(int numberOfBytes, const void *sourceBuffer);
    virtual void close();
    virtual unsigned char *readEntireFileAndClose();
    virtual bool isZlibCompressed() const;
    virtual int  getZlibCompressedLength() const;
    virtual void getZlibCompressedDataAndClose(unsigned char *&compressedBuffer, int &compressedBufferLength);
private:
    static void remove();
    unsigned char *decompress() const;
    void createMemoryFile();
    int            m_uncompressedLength;
    unsigned char *m_compressedData;
    int            m_compressedLength;
    bool           m_ownsData;
    MemoryFile    *m_memoryFile;
};

class FileStreamerFile : public AbstractFile
{
public:
    static void install();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);
    FileStreamerFile(PriorityType priority, FileStreamer::File &file);
    FileStreamerFile(PriorityType priority, FileStreamer::File &file, int baseOffset, int length);
    virtual ~FileStreamerFile();
    virtual bool isOpen() const;
    virtual int  length() const;
    virtual int  tell() const;
    virtual bool seek(SeekType seekType, int offset);
    virtual int  read(void *destinationBuffer, int numberOfBytes);
    virtual int  write(int numberOfBytes, const void *sourceBuffer);
    virtual void flush();
    virtual void close();
private:
    static void remove();
    FileStreamer::File *m_file;
    bool                m_owner;
    int                 m_baseOffset;
    int                 m_length;
    int                 m_offset;
};

#endif
