// Sound3dTemplate.cpp -- see Sound3dTemplate.h.
#include "Sound3dTemplate.h"

#include "Fatal.h"
#include "Sound3d.h"
#include "SoundTemplateList.h"

#include <cstring>
#include <exception>

namespace
{
    const Tag TAG_SD3D = TAG_STR("SD3D");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_SD2D = TAG_STR("SD2D");

    void putTagBE(std::vector<uint8_t> &b, uint32_t tag) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<uint8_t>(tag >> (8 * i))); }
    void putU32BE(std::vector<uint8_t> &b, uint32_t v) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); }

    std::string tagText(Tag t)
    {
        std::string s;
        for (int i = 0; i < 4; ++i)
        {
            const unsigned c = (t >> (24 - 8 * i)) & 0xff;
            s += (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';
        }
        return s;
    }
}

Sound3dTemplate::Sound3dTemplate() : Sound2dTemplate() {}
Sound3dTemplate::Sound3dTemplate(const char *name) : Sound2dTemplate(name) {}
Sound3dTemplate::~Sound3dTemplate() {}

// new Sound3d (Sound3d MemoryBlockManager) bound to SoundId(0, name)
Sound2 *Sound3dTemplate::createSound() const
{
    return new Sound3d(this, SoundId(0, getName()));
}

SoundTemplate *Sound3dTemplate::create(const char *name, Iff &iff)
{
    Sound3dTemplate *t = new Sound3dTemplate(name);
    t->load(iff);
    return t;
}

void Sound3dTemplate::install()
{
    SoundTemplateList::assignBinding(getTag(), create);
}

void Sound3dTemplate::remove()
{
    SoundTemplateList::removeBinding(getTag());
}

bool Sound3dTemplate::parse3d(Iff &iff, SoundTemplateData &d, int &data3dVersion, std::string *error)
{
    try
    {
        iff.enterForm(TAG_SD3D);
        if (!Sound2dTemplate::parse(iff, d, error))
            return false;
        const Tag version = iff.getCurrentName();
        d.has3dDistance = false;
        if (version == TAG_0000)
        {
            iff.enterChunk(TAG_0000);
            d.distance3d = iff.read_float();              // stored at +0x8c, i.e. overrides the 2D distance
            d.has3dDistance = true;
            (void)iff.read_float();                       // second float is read and discarded
            d.bytesLeftIn3dChunk = iff.getChunkLengthLeft();
            iff.exitChunk();
            data3dVersion = 0;
        }
        else if (version == TAG_0001)
        {
            iff.enterChunk(TAG_0001);                     // empty
            d.bytesLeftIn3dChunk = iff.getChunkLengthLeft();
            iff.exitChunk();
            data3dVersion = 1;
        }
        else
        {
            if (error) *error = "Unsupported data version: " + tagText(version);   // string
            return false;
        }
        iff.exitForm();
        return true;
    }
    catch (const std::exception &e)
    {
        if (error) *error = std::string("Sound3dTemplate::parse: ") + e.what();
        return false;
    }
}

// The 2D part is applied first (forceCacheSample = true, 2D post-load rules included), then the 3D chunk may override the
// distance (v0), then the attenuation method is forced to AM_3d (`*(this+0x88) = 2`, end).
void Sound3dTemplate::apply3d(const SoundTemplateData &d)
{
    apply(d, true);
    if (d.has3dDistance)
        m_distanceAtMaxVolume = d.distance3d;
    m_attenuationMethod = Audio::AM_3d;
}

void Sound3dTemplate::load(Iff &iff)
{
    SoundTemplateData d;
    int v3d = -1;
    std::string error;
    if (!parse3d(iff, d, v3d, &error))
    {
        Fatal("%s", error.c_str());
        return;
    }
    apply3d(d);
}

// FORM SD3D { <FORM SD2D, version 0003>, CHUNK 0001 (empty) }
void Sound3dTemplate::write(std::vector<uint8_t> &out) const
{
    std::vector<uint8_t> twoD;
    Sound2dTemplate::write(twoD);
    // inner SD2D form is written without the leading FORM header of a top level write: it is itself a FORM SD2D
    const uint32_t body = static_cast<uint32_t>(twoD.size()) + 8;      // + empty chunk "0001" (tag + size, no payload)
    putTagBE(out, TAG_FORM);
    putU32BE(out, 4 + body);
    putTagBE(out, TAG_SD3D);
    out.insert(out.end(), twoD.begin(), twoD.end());
    putTagBE(out, TAG_0001);
    putU32BE(out, 0);
}
