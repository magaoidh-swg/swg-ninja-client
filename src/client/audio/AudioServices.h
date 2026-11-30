// AudioServices.h -- the small set of engine services clientAudio calls that live in other modules.
//
//   AudioFileSystem   TreeFile::open(path, priority, allowFail) -> AbstractFile (used by the Miles file callbacks and
//                     the .snd loader), the size query and the existence query.
//                     The two queries never open or read the file in the original.  The TreeFile of this code base is an
//                     instance class and returns whole files; AudioFileSystem wraps whichever instance the application mounted.
//                     Read-only.
//   AudioOptions      OptionManager::registerOption(&var, section, key) for bool / float / int / string:
//                     the variable pointer is appended to the option list, then
//                     `*var = ConfigFile::getKeyX(section, key, *var)` when a ConfigFile is installed (the earlier registrations of
//                     the same section/key only supply the default, which is the variable itself).  The options UI that reads the
//                     list (OptionManager) is not part of this package; the registry is exposed for it.
#ifndef SWG_CLIENT_AUDIO_AUDIOSERVICES_H
#define SWG_CLIENT_AUDIO_AUDIOSERVICES_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class ConfigFile;
class TreeFile;

// An opened file, positioned at 0.  Mirrors the AbstractFile slots clientAudio uses:
//   +0x08 length, +0x0c tell, +0x10 seek(whence, offset), +0x14 read(buffer, bytes), +0x20 close, +0x24 readEntireFileAndClose.
class AudioFile
{
public:
    explicit AudioFile(std::vector<uint8_t> bytes) : m_bytes(std::move(bytes)), m_position(0) {}
    int  length() const { return static_cast<int>(m_bytes.size()); }              // vtable +0x08
    int  tell() const { return static_cast<int>(m_position); }                    // vtable +0x0c
    void seek(int whence, int offset);                                            // vtable +0x10 (0 begin, 1 current, 2 end)
    int  read(void *buffer, int bytes);                                           // vtable +0x14
    // AbstractFile::readEntireFileAndClose: runs the file read hook first, then returns
    // the whole file.  Every whole-file read of the original goes through it (Iff loads, the sample cache
    // getSampleInformation); opens, size and existence queries and the Miles stream callbacks do not.
    const std::vector<uint8_t> &readEntireFile();
    const std::vector<uint8_t> &data() const { return m_bytes; }
private:
    std::vector<uint8_t> m_bytes;
    size_t               m_position;
};

class AudioFileSystem
{
public:
    virtual ~AudioFileSystem() {}
    // returns null when the file does not exist
    virtual std::unique_ptr<AudioFile> open(const char *path) = 0;
    // TreeFile size query: the length of the file, -1 when it does not exist.  The default opens the file.
    virtual int getFileSize(const char *path);
    // TreeFile::exists.  The default opens the file.
    virtual bool exists(const char *path);
};

// AudioFileSystem over a TreeFile VFS (not owned).
class TreeFileAudioFileSystem : public AudioFileSystem
{
public:
    explicit TreeFileAudioFileSystem(const TreeFile *vfs) : m_vfs(vfs) {}
    std::unique_ptr<AudioFile> open(const char *path) override;
    int getFileSize(const char *path) override;          // resolved TOC entry / loose file size, nothing is read
    bool exists(const char *path) override;
private:
    const TreeFile *m_vfs;
};

namespace AudioServices
{
    // Hook run before a blocking whole-file read (set by Audio::install to Audio::serve): keeps
    // the Miles mixer serviced while the main thread waits on the disk.  Called by AudioFile::readEntireFile only, as the
    // original calls it from AbstractFile::readEntireFileAndClose only.
    typedef void (*FileReadHook)();
    void setFileReadHook(FileReadHook hook);
    FileReadHook getFileReadHook();

    // File system used by Audio (sample cache, streams, music table).  Not owned; nullptr clears.
    void setFileSystem(AudioFileSystem *fileSystem);
    AudioFileSystem *getFileSystem();
}

namespace AudioOptions
{
    enum Type { T_bool = 0, T_float = 1, T_int = 2, T_string = 3 };    // option type ids passed

    struct Registered
    {
        Type        type;
        const char *section;
        const char *key;
        void       *variable;
    };

    // The ConfigFile consulted by registerX.  nullptr = none installed.
    void setConfigFile(const ConfigFile *config);
    const ConfigFile *getConfigFile();

    void registerBool(bool *variable, const char *section, const char *key);
    void registerFloat(float *variable, const char *section, const char *key);
    void registerInt(int *variable, const char *section, const char *key);
    void registerString(std::string *variable, const char *section, const char *key);

    const std::vector<Registered> &registered();
    void clear();
}

#endif
