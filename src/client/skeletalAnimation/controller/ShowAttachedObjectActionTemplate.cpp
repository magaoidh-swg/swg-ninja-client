// ShowAttachedObjectActionTemplate.cpp -- see ShowAttachedObjectActionTemplate.h.
#include "ShowAttachedObjectActionTemplate.h"
#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "ShowAttachedObjectAction.h"

namespace
{
    const Tag TAG_SOAT = TAG_STR("SOAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void ShowAttachedObjectActionTemplate::install()
{
    ShowAttachedObjectAction::install();                      // memory block manager "ShowAttachedObjectAction"
    PlaybackScriptTemplate::registerActionTemplate(TAG_SOAT, create);
    s_installed = true;
    ExitChain::add(remove, "ShowAttachedObjectActionTemplate", 0, false);
}

void ShowAttachedObjectActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_SOAT);
}

bool ShowAttachedObjectActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *ShowAttachedObjectActionTemplate::create(Iff &iff) { return new ShowAttachedObjectActionTemplate(iff); }

ShowAttachedObjectActionTemplate::ShowAttachedObjectActionTemplate(Iff &iff)
    : m_isShowCommand(false), m_hardpointNameVariable(TAG_NONE), m_actorIndex(-1), m_hideCommandThreadIndex(-1), m_hideCommandActionIndex(-1)
{
    iff.enterForm(TAG_SOAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

ShowAttachedObjectActionTemplate::~ShowAttachedObjectActionTemplate() {}

PlaybackAction *ShowAttachedObjectActionTemplate::createPlaybackAction() const { return new ShowAttachedObjectAction(*this); }

void ShowAttachedObjectActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_isShowCommand = iff.read_uint8() != 0;
    m_hardpointNameVariable = iff.read_uint32();
    m_actorIndex = static_cast<int>(iff.read_uint8());
    m_hideCommandThreadIndex = static_cast<int>(iff.read_uint8());
    m_hideCommandActionIndex = static_cast<int>(iff.read_uint8());
    iff.exitChunk();
    iff.exitForm();
}
