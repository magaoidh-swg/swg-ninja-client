// Sound3dTemplate.h -- the "SD3D" sound template: a Sound2dTemplate plus a version chunk, forced to 3D attenuation.
#ifndef SWG_CLIENT_AUDIO_SOUND3DTEMPLATE_H
#define SWG_CLIENT_AUDIO_SOUND3DTEMPLATE_H

#include "Sound2dTemplate.h"

class Sound3dTemplate : public Sound2dTemplate
{
public:
    Sound3dTemplate();
    explicit Sound3dTemplate(const char *name);
    virtual ~Sound3dTemplate();

    virtual Sound2 *createSound() const;
    static SoundTemplate *create(const char *name, Iff &iff);
    static void install();
    static void remove();
    static Tag getTag() { return TAG(S, D, 3, D); }

    virtual bool is3d() const { return true; }
    virtual void load(Iff &iff);
    virtual void write(std::vector<uint8_t> &out) const;

    // Parse FORM SD3D into plain data (2D part + the 3D chunk).  `data3dVersion` is 0 or 1.
    static bool parse3d(Iff &iff, SoundTemplateData &data, int &data3dVersion, std::string *error);
    void apply3d(const SoundTemplateData &data);

private:
    Sound3dTemplate(const Sound3dTemplate &);
    Sound3dTemplate &operator=(const Sound3dTemplate &);
};

#endif
