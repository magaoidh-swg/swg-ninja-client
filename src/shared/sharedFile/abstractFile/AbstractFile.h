// AbstractFile.h -- fileInterface: AbstractFile, StdioFile and the file factories.
#ifndef SWG_SHAREDFILE_ABSTRACTFILE_H
#define SWG_SHAREDFILE_ABSTRACTFILE_H

#include <cstdio>
#include <cstddef>

class AbstractFile
{
public:
    typedef void (*AudioServeFunction)();
    enum SeekType { SeekBegin, SeekCurrent, SeekEnd };
    enum PriorityType { PriorityLow, PriorityData, PriorityAudioVideo };

    static void setAudioServe(AudioServeFunction audioServeFunction);

    explicit AbstractFile(PriorityType priority);
    virtual ~AbstractFile();
    virtual bool isOpen() const = 0;
    virtual int  length() const = 0;
    virtual int  tell() const = 0;
    virtual bool seek(SeekType seekType, int offset) = 0;
    virtual int  read(void *destinationBuffer, int numberOfBytes) = 0;
    virtual int  write(int numberOfBytes, const void *sourceBuffer) = 0;
    virtual void flush();
    virtual void close() = 0;
    virtual unsigned char *readEntireFileAndClose();
    virtual bool isZlibCompressed() const;
    virtual int  getZlibCompressedLength() const;
    virtual void getZlibCompressedDataAndClose(unsigned char *&compressedBuffer, int &compressedBufferLength);

    PriorityType getPriority() const { return m_priority; }

protected:
    PriorityType m_priority;
private:
    AbstractFile(const AbstractFile &);
    AbstractFile &operator=(const AbstractFile &);
};

class AbstractFileFactory
{
public:
    virtual ~AbstractFileFactory() {}
    virtual AbstractFile *createFile(const char *filename, const char *openType) = 0;
};

class StdioFile : public AbstractFile
{
public:
    StdioFile(const char *fileName, const char *mode);
    virtual ~StdioFile();
    virtual bool isOpen() const;
    virtual int  length() const;
    virtual int  tell() const;
    virtual bool seek(SeekType seekType, int offset);
    virtual int  read(void *destinationBuffer, int numberOfBytes);
    virtual int  write(int numberOfBytes, const void *sourceBuffer);
    virtual void flush();
    virtual void close();
private:
    void switchToRead();
    FILE *m_file;
    bool  m_lastWrite;
};

class StdioFileFactory : public AbstractFileFactory
{
public:
    virtual AbstractFile *createFile(const char *filename, const char *openType);
};

#endif
