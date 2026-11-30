// CuiSocials.h -- the layout of one entry of the string table "socials" (the lines of a social) and the message record the social messages travel in.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALS_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALS_H

#include <cstdint>

namespace CuiSocials
{
    // The lines of a social entry.  Line 0 is the command name, lines 1-3 the animations (a "~" means none), line 4 the error text for a missing target,
    // the rest the messages: LMF_<recipient>_<user gender>_Target_<target>.
    enum LocalizedMessageFormat
    {
        LMF_Name,                        // 0
        LMF_Animation_Target_None,       // 1
        LMF_Animation_Target_Self,       // 2
        LMF_Animation_Target_Other,      // 3
        LMF_Error_No_Target,             // 4
        LMF_Self___N_Target_None,        // 5
        LMF_Self___M_Target_None,
        LMF_Self___F_Target_None,
        LMF_Other__N_Target_None,
        LMF_Other__M_Target_None,
        LMF_Other__F_Target_None,        // 10
        LMF_Self___N_Target_Self,
        LMF_Self___M_Target_Self,
        LMF_Self___F_Target_Self,
        LMF_Other__N_Target_Self,
        LMF_Other__M_Target_Self,        // 15
        LMF_Other__F_Target_Self,
        LMF_Self___N_Target_C_N,
        LMF_Self___N_Target_C_M,
        LMF_Self___N_Target_C_F,
        LMF_Self___M_Target_C_N,         // 20
        LMF_Self___M_Target_C_M,
        LMF_Self___M_Target_C_F,
        LMF_Self___F_Target_C_N,
        LMF_Self___F_Target_C_M,
        LMF_Self___F_Target_C_F,         // 25
        LMF_Other__N_Target_C_N,
        LMF_Other__N_Target_C_M,
        LMF_Other__N_Target_C_F,
        LMF_Other__M_Target_C_N,
        LMF_Other__M_Target_C_M,         // 30
        LMF_Other__M_Target_C_F,
        LMF_Other__F_Target_C_N,
        LMF_Other__F_Target_C_M,
        LMF_Other__F_Target_C_F,
        LMF_Target_N_Target_C_N,         // 35
        LMF_Target_N_Target_C_M,
        LMF_Target_N_Target_C_F,
        LMF_Target_M_Target_C_N,
        LMF_Target_M_Target_C_M,
        LMF_Target_M_Target_C_F,         // 40
        LMF_Target_F_Target_C_N,
        LMF_Target_F_Target_C_M,
        LMF_Target_F_Target_C_F,
        LMF_Null                         // 44 (0x2c): the number of lines a complete entry has
    };
}

// MessageQueueSocial: ctor(source, target, socialType, animationOk, textOk).  Layout: +8 source NetworkId, +0x10 target NetworkId, +0x18 social type
// +0x1c flags byte (bit 0 the animation may play, bit 1 the text may print).  Ids are the NetworkId values (0 is NetworkId::cms_invalid).
struct MessageQueueSocial
{
    MessageQueueSocial() : sourceId(0), targetId(0), socialType(0), animationOk(true), textOk(true) {}
    MessageQueueSocial(int64_t source, int64_t target, uint32_t type, bool animation, bool text)
        : sourceId(source), targetId(target), socialType(type), animationOk(animation), textOk(text)
    {
    }
    bool isAnimationOk() const { return animationOk; }
    bool isTextOk() const { return textOk; }
    int64_t getSourceId() const { return sourceId; }
    int64_t getTargetId() const { return targetId; }
    uint32_t getSocialType() const { return socialType; }

    int64_t sourceId;
    int64_t targetId;
    uint32_t socialType;
    bool animationOk;
    bool textOk;
};

#endif
