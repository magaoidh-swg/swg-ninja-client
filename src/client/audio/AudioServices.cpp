// AudioServices.cpp -- see AudioServices.h.
// OptionManager behaviour follows the original.  Value lookup
// (bool / float / int): earlier registrations of the same section+key supply the default (it is the variable
// itself), otherwise `ConfigFile::getKeyX(section, key, default)` when a ConfigFile is installed.
#include "AudioServices.h"

#include "ConfigFile.h"
#include "TreeFile.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <system_error>

void AudioFile::seek(int whence, int offset)
{
    long long target = 0;
    switch (whence)
    {
    case 0: target = offset; break;
    case 1: target = static_cast<long long>(m_position) + offset; break;
    default: target = static_cast<long long>(m_bytes.size()) + offset; break;
    }
    if (target < 0) target = 0;
    if (target > static_cast<long long>(m_bytes.size())) target = static_cast<long long>(m_bytes.size());
    m_position = static_cast<size_t>(target);
}

int AudioFile::read(void *buffer, int bytes)
{
    if (bytes <= 0) return 0;
    const size_t available = m_bytes.size() - m_position;
    const size_t n = available < static_cast<size_t>(bytes) ? available : static_cast<size_t>(bytes);
    if (n) std::memcpy(buffer, m_bytes.data() + m_position, n);
    m_position += n;
    return static_cast<int>(n);
}

const std::vector<uint8_t> &AudioFile::readEntireFile()
{
    if (AudioServices::FileReadHook hook = AudioServices::getFileReadHook())
        hook();
    m_position = m_bytes.size();                      // seek(begin, 0), then one read of length bytes
    return m_bytes;
}

int AudioFileSystem::getFileSize(const char *path)
{
    std::unique_ptr<AudioFile> f = open(path);
    return f ? f->length() : -1;
}

bool AudioFileSystem::exists(const char *path)
{
    return open(path) != nullptr;
}

std::unique_ptr<AudioFile> TreeFileAudioFileSystem::open(const char *path)
{
    if (!m_vfs || !path)
        return nullptr;
    std::vector<uint8_t> bytes;
    if (!m_vfs->open(path, bytes))
        return nullptr;
    return std::unique_ptr<AudioFile>(new AudioFile(std::move(bytes)));
}

int TreeFileAudioFileSystem::getFileSize(const char *path)
{
    if (!m_vfs || !path)
        return -1;
    TreeFile::Resolved r;
    if (!m_vfs->resolve(path, r))
        return -1;
    if (r.entry != nullptr)
        return static_cast<int>(r.entry->size);
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(std::filesystem::path(r.looseFile), ec);
    return ec ? -1 : static_cast<int>(size);
}

bool TreeFileAudioFileSystem::exists(const char *path)
{
    return m_vfs != nullptr && path != nullptr && m_vfs->exists(path);
}

namespace
{
    AudioFileSystem *s_fileSystem = nullptr;
    const ConfigFile *s_config = nullptr;
    std::vector<AudioOptions::Registered> s_registered;
}

namespace { AudioServices::FileReadHook s_fileReadHook = nullptr; }
void AudioServices::setFileReadHook(FileReadHook hook) { s_fileReadHook = hook; }
AudioServices::FileReadHook AudioServices::getFileReadHook() { return s_fileReadHook; }

void AudioServices::setFileSystem(AudioFileSystem *fileSystem) { s_fileSystem = fileSystem; }
AudioFileSystem *AudioServices::getFileSystem() { return s_fileSystem; }

void AudioOptions::setConfigFile(const ConfigFile *config) { s_config = config; }
const ConfigFile *AudioOptions::getConfigFile() { return s_config; }
const std::vector<AudioOptions::Registered> &AudioOptions::registered() { return s_registered; }
void AudioOptions::clear() { s_registered.clear(); }

void AudioOptions::registerBool(bool *variable, const char *section, const char *key)
{
    Registered r = { T_bool, section, key, variable };
    s_registered.push_back(r);
    if (s_config && section && key)
        *variable = s_config->getKeyBool(section, key, 0, *variable);
}

void AudioOptions::registerFloat(float *variable, const char *section, const char *key)
{
    Registered r = { T_float, section, key, variable };
    s_registered.push_back(r);
    if (s_config && section && key)
        *variable = s_config->getKeyFloat(section, key, 0, *variable);
}

void AudioOptions::registerInt(int *variable, const char *section, const char *key)
{
    Registered r = { T_int, section, key, variable };
    s_registered.push_back(r);
    if (s_config && section && key)
        *variable = s_config->getKeyInt(section, key, 0, *variable);
}

void AudioOptions::registerString(std::string *variable, const char *section, const char *key)
{
    Registered r = { T_string, section, key, variable };
    s_registered.push_back(r);
    if (s_config && section && key)
        *variable = s_config->getKeyString(section, key, 0, *variable);
}
