// FileName.h -- asset file-name builder / stripper.
#ifndef SWG_UTILITY_SERVICES_FILENAME_H
#define SWG_UTILITY_SERVICES_FILENAME_H

class FileName
{
public:
    enum Path
    {
        P_none,
        P_animationMap,
        P_camera,
        P_inputmap,
        P_appearance,
        P_animation,
        P_music,
        P_object,
        P_sample,
        P_scene,
        P_script,
        P_shader,
        P_shaderEffect,
        P_terrain,
        P_texture,
        P_COUNT
    };

    struct Table { const char *path; const char *ext; };

    explicit FileName(const char *newName);
    FileName(const char *path, const char *filename, const char *ext = 0);
    FileName(Path path, const char *filename, const char *ext = 0);
    ~FileName();

    operator const char *() const { return fullName; }
    const char *getString() const { return fullName; }

    void set(const char *newName);
    void stripPathAndExt();
    void stripSpecificPathAndExt(Path path);

    static void stripPathAndExt(char *nameBuffer, int nameBufferLength);
    static void stripPath(char *nameBuffer, int nameBufferLength);
    static void stripSpecificPathAndExt(Path path, char *nameBuffer, int nameBufferLength);

    static const Table &getTableEntry(Path path);

private:
    FileName();
    FileName(const FileName &);
    FileName &operator=(const FileName &);

    char *fullName;
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(FileName) == 4, "FileName is a single char * (heap string)");
#endif

#endif
