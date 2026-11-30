// AudioTypes.h -- clientAudio enums, SoundId and SampleId.
//
// Enum values of the original:
//   AttenuationMethod  name table: 0 "attenuation: none", 1 "attenuation: 2D", 2 "attenuation: 3D", else "invalid".
//   SoundCategory      the pre-CU client has 13 categories (loop bound 0xd in Audio::install initialising the
//                      volume array): 0 ambient 1 explosion 2 item 3 movement 4 userInterface 5 vehicle 6 vocalization
//                      7 weapon 8 backGroundMusic 9 playerMusic 10 machine 11 installation 12 combatMusic.  The volume
//                      setters group them: sound effects -> 1,2,5,6,7,3,0,10,11, background music -> 8, player music -> 9,
//                      user interface -> 4.  The template loader re-organises priorities (category 0 -> 5, 9 -> 3).
//   PlayBackStatus     for a sound: 0 = unknown sound, else 3 - isDone; for a sample: Miles status 2 -> stored status, 4 -> 2, else 3.
//   RoomType           26 values + RT_notSupported (0x1a); engine <-> Miles EAX mapping tables.
#ifndef SWG_CLIENT_AUDIO_AUDIOTYPES_H
#define SWG_CLIENT_AUDIO_AUDIOTYPES_H

#include "CrcString.h"
#include "CrcStrings.h"

// The Audio enums (AttenuationMethod, PlayBackStatus, SoundCategory, RoomType) live in Audio.h (class Audio).

// SoundId -- a playing-sound handle: an integer id plus the sample path it was created for.
// Binary layout: sizeof == 0x20c = { int id; TemporaryCrcString path (0x208) }  (map node value at +0x10 of the sound map,
// Sound2* at +0x21c; ctor (id only) (id,path), copy, assign, id getter
// invalidate -> id = 0).  operator< compares ids only (the map comparator at reads `*(int*)(node+0x10)`).
class SoundId
{
public:
    SoundId();
    SoundId(const SoundId &rhs);
    explicit SoundId(int id);
    SoundId(int id, const char *path);
    SoundId &operator=(const SoundId &rhs);

    int  getId() const { return m_id; }
    const TemporaryCrcString &getPath() const { return m_path; }
    void invalidate() { m_id = 0; }
    bool isValid() const;                        // Audio::isSoundValid
    bool operator<(const SoundId &rhs) const { return m_id < rhs.m_id; }

private:
    int                m_id;
    TemporaryCrcString m_path;
};

// SampleId -- opaque id of a Miles sample/stream slot (map key of the 2D / 3D / stream sample maps).  Binary: a single int;
// ctor (id), default (0), getter, invalidate, isValid (id > 0).
class SampleId
{
public:
    SampleId() : m_id(0) {}
    explicit SampleId(int id) : m_id(id) {}
    int  getId() const { return m_id; }
    void invalidate() { m_id = 0; }
    bool isValid() const { return 0 < m_id; }
    bool operator<(const SampleId &rhs) const { return m_id < rhs.m_id; }
private:
    int m_id;
};

#endif
