// AnimationMessageActionTemplate.cpp -- see AnimationMessageActionTemplate.h.
#include "AnimationMessageActionTemplate.h"
#include "AnimationMessageAction.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include <string>

namespace
{
    const Tag TAG_AMSG = TAG_STR("AMSG");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;

    std::string tagText(Tag tag)
    {
        std::string text(4, '?');
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char c = static_cast<unsigned char>((tag >> (24 - 8 * i)) & 0xff);
            if (c >= 0x20 && c < 0x7f)
                text[static_cast<size_t>(i)] = static_cast<char>(c);
        }
        return text;
    }
}

void AnimationMessageActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_AMSG, create);
    s_installed = true;
    ExitChain::add(remove, "AnimationMessageActionTemplate", 0, false);
}

void AnimationMessageActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_AMSG);
}

bool AnimationMessageActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *AnimationMessageActionTemplate::create(Iff &iff) { return new AnimationMessageActionTemplate(iff); }

AnimationMessageActionTemplate::AnimationMessageActionTemplate(Iff &iff) : m_messageNameVariable(TAG_0000), m_actorIndex(-1)
{
    iff.enterForm(TAG_AMSG);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        Fatal("unsupported AnimationMessageActionTemplate version [%s]", tagText(version).c_str());
    iff.exitForm();
}

AnimationMessageActionTemplate::~AnimationMessageActionTemplate() {}

PlaybackAction *AnimationMessageActionTemplate::createPlaybackAction() const { return new AnimationMessageAction(*this); }

void AnimationMessageActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = static_cast<int>(iff.read_int16());
    m_messageNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
