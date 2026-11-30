// SwgCuiChatWindowTab.cpp -- SwgCuiChatWindow::Tab, see SwgCuiChatWindowTypes.h.
#include "SwgCuiChatWindowTypes.h"

#include "ChatLogManager.h"
#include "ConfigClientUserInterfaceChat.h"
#include "CuiChatHost.h"
#include "CuiChatManager.h"
#include "Fatal.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>

namespace
{
    int s_lastTabId = 0;

    // the CuiSettings key prefixes (static strings, initialisers)
    const char *const s_numChannelsPrefix = "numChannels";
    const char *const s_tabIdPrefix = "tabId";
    const char *const s_channelIdPrefix = "channelId";
    const char *const s_channelNamePrefix = "channelName";
    const char *const s_defaultChannelTypePrefix = "defaultChannelType";
    const char *const s_defaultChannelNamePrefix = "defaultChannelName";
    const char *const s_channelIsPublicPrefix = "channelIsPublic";
    const char *const s_userAssignedNamePrefix = "userAssignedName";
    const char *const s_saveUserAssignedNamePrefix = "saveUserAssignedName";
    const char *const s_textPrefix = "text";

    std::string keyFor(const char *prefix, int index)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s_%d", prefix, index);
        return buf;
    }
    std::string keyFor(const char *prefix, int index, int channelIndex)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s_%d_%d", prefix, index, channelIndex);
        return buf;
    }
}

int SwgCuiChatWindow::Tab::getLastTabId() { return s_lastTabId; }

SwgCuiChatWindow::Tab::Tab()
    : m_defaultChannel(), m_channels(new ChannelSet), m_modifiedChannels(new ChannelSet), m_text(), m_name(), m_userAssignedName(), m_hasUserAssignedName(false),
      m_modified(false), m_tabId(++s_lastTabId), m_charactersCut(0)
{
}

// the modified channels are not copied, the "user assigned name" flag and the cut count restart
SwgCuiChatWindow::Tab::Tab(const Tab &rhs)
    : UINotificationServer(), m_defaultChannel(rhs.m_defaultChannel), m_channels(new ChannelSet(*rhs.m_channels)), m_modifiedChannels(new ChannelSet), m_text(rhs.m_text),
      m_name(rhs.m_name), m_userAssignedName(rhs.m_userAssignedName), m_hasUserAssignedName(false), m_modified(false), m_tabId(++s_lastTabId), m_charactersCut(0)
{
}

SwgCuiChatWindow::Tab::~Tab()
{
    delete m_channels;
    m_channels = nullptr;
    delete m_modifiedChannels;
    m_modifiedChannels = nullptr;
}

SwgCuiChatWindow::Tab &SwgCuiChatWindow::Tab::operator=(const Tab &rhs) { return copy(rhs, true); }

SwgCuiChatWindow::Tab &SwgCuiChatWindow::Tab::copy(const Tab &rhs, bool copyText)
{
    m_defaultChannel = rhs.m_defaultChannel;
    *m_channels = *rhs.m_channels;
    m_modifiedChannels->clear();

    if (copyText)
        m_text = rhs.m_text;

    m_name = rhs.m_name;
    m_userAssignedName = rhs.m_userAssignedName;
    m_hasUserAssignedName = rhs.m_hasUserAssignedName;
    m_modified = false;

    SendNotification(UINotification::ObjectChanged, nullptr);
    return *this;
}

bool SwgCuiChatWindow::Tab::hasChannel(const ChannelId &id) const { return m_channels->find(id) != m_channels->end(); }

void SwgCuiChatWindow::Tab::addChannel(const ChannelId &id)
{
    if (id.type == CT_none || hasChannel(id))
        return;

    const bool empty = m_channels->empty();
    m_channels->insert(id);

    if (empty)
        setDefaultChannel(id);
}

void SwgCuiChatWindow::Tab::removeChannel(const ChannelId &id)
{
    const ChannelId removed(id);           // the argument may live inside the set it is removed from
    m_channels->erase(removed);

    if (removed == m_defaultChannel)
    {
        if (!m_channels->empty())
            setDefaultChannel(*m_channels->begin());
        else
            setDefaultChannel(ChannelId());
    }
}

void SwgCuiChatWindow::Tab::setDefaultChannel(const ChannelId &id)
{
    const ChannelId copyOfId(id);
    addChannel(copyOfId);
    m_defaultChannel = copyOfId;
    updateName(true);
}

void SwgCuiChatWindow::Tab::getChannels(ChannelVector &cv) const { cv.assign(m_channels->begin(), m_channels->end()); }

bool SwgCuiChatWindow::Tab::channelsEmpty() const { return m_channels->empty(); }

// appends the text (without the trailing line break) to the tab text, logs it, and trims the text to the configured number of lines
void SwgCuiChatWindow::Tab::appendText(const ChannelId &id, const Unicode::String &str)
{
    if (id.type != CT_none && !hasChannel(id))
        return;

    if (str.empty())
    {
        Warning("Attempt to SwgCuiChatWindow::Tab::appendText empty string");
        return;
    }

    Unicode::String fixupStr;
    if (!CuiChatManager::getChatBoxTimestamp())
        fixupStr = str;
    else
    {
        int hour = 0, minute = 0, second = 0;
        CuiChatHost::get().getLocalTime(hour, minute, second);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d ", hour, minute, second);

        // rip off any leading line breaks
        const size_t skipped = str.find_first_not_of(Unicode::whitespace);
        if (skipped != Unicode::String::npos)
            fixupStr = Unicode::narrowToWide(buf) + str.substr(skipped);
    }

    getAppendableText(m_text, fixupStr);

    ChatLogManager::appendLine(Unicode::narrowToWide("[") + m_name + Unicode::narrowToWide("] ") + fixupStr);

    m_text += fixupStr;

    // clamp the buffer length
    const int lineCount = getLineCount();
    if (lineCount > ConfigClientUserInterfaceChat::getChatTabMaxTextLines())
        m_charactersCut += removeLeadingLines(lineCount - ConfigClientUserInterfaceChat::getChatTabMaxTextLines());

    setModified(id, true, true);
}

// strips the line break at the end of `str` and adds one in front when `current` does not end with one
void SwgCuiChatWindow::Tab::getAppendableText(const Unicode::String &current, Unicode::String &str) const
{
    if (str.empty())
        return;

    if (str[str.size() - 1] == '\n')
        str.erase(str.size() - 1);

    if (!current.empty() && current[current.size() - 1] != '\n' && (str.empty() ? 0 : str[0]) != '\n')
        str.insert(static_cast<size_t>(0), 1, static_cast<Unicode::unicode_char_t>('\n'));
}

int SwgCuiChatWindow::Tab::getLineCount() const
{
    int count = 0;
    for (Unicode::String::const_iterator it = m_text.begin(); it != m_text.end(); ++it)
        if (*it == '\n')
            ++count;
    return count;
}

// removes `num` lines from the front of the text, returns the number of characters removed
int SwgCuiChatWindow::Tab::removeLeadingLines(int num)
{
    int count = 0;
    size_t pos = 0;

    for (; pos != Unicode::String::npos && count < num; ++count)
    {
        pos = m_text.find('\n', pos);
        if (pos == Unicode::String::npos)
            break;
        ++pos;
    }

    int numCharsCut = 0;
    if (pos != Unicode::String::npos)
    {
        numCharsCut = static_cast<int>(pos);
        m_text.erase(0, pos);
    }
    else
    {
        numCharsCut = static_cast<int>(m_text.size());
        m_text.clear();
    }
    return numCharsCut;
}

// The 2005 function does not compare before it assigns and only the display name branch notifies; it also stores the name into the user assigned
// name member (the member then keeps the automatic name until the user assigns another).
void SwgCuiChatWindow::Tab::updateName(bool notify)
{
    if (!m_userAssignedName.empty())
    {
        m_name = m_userAssignedName;
        return;
    }

    if (m_defaultChannel.getDisplayName() == m_name)
        return;

    m_name = m_defaultChannel.getDisplayName();
    m_userAssignedName = m_name;
    m_hasUserAssignedName = false;

    if (notify)
        SendNotification(UINotification::ObjectChanged, nullptr);
}

void SwgCuiChatWindow::Tab::mergeTab(const Tab &rhs)
{
    for (ChannelSet::const_iterator it = rhs.m_channels->begin(); it != rhs.m_channels->end(); ++it)
        m_channels->insert(*it);
    m_defaultChannel = rhs.m_defaultChannel;
}

bool SwgCuiChatWindow::Tab::isModified(const ChannelId &id) const { return m_modifiedChannels->find(id) != m_modifiedChannels->end(); }

void SwgCuiChatWindow::Tab::setModified(const ChannelId &id, bool b, bool notify)
{
    if (id.type != CT_none && !hasChannel(id))
        return;

    if (isModified(id))
    {
        // the channel is already flagged modified
        if (b)
            return;
        m_modifiedChannels->erase(id);
    }
    else
    {
        if (!b)
            return;
        if (id.type != CT_none)
            m_modifiedChannels->insert(id);
    }

    if (notify)
        SendNotification(UINotification::ObjectChanged, nullptr);
}

void SwgCuiChatWindow::Tab::setUnmodified(bool notify)
{
    if (!m_modifiedChannels->empty())
    {
        m_modifiedChannels->clear();
        m_charactersCut = 0;
        if (notify)
            SendNotification(UINotification::ObjectChanged, nullptr);
    }
}

// drops the modified flags of the channels `rhs` shows; true when a modified channel remains that `rhs` does not show
bool SwgCuiChatWindow::Tab::updateModifiedDifference(const Tab &rhs, bool notify)
{
    bool found = false;
    bool changed = false;
    for (ChannelSet::iterator it = m_modifiedChannels->begin(); it != m_modifiedChannels->end();)
    {
        if (rhs.hasChannel(*it))
        {
            it = m_modifiedChannels->erase(it);
            changed = true;
        }
        else
        {
            found = true;
            ++it;
        }
    }

    if (changed && notify)
        SendNotification(UINotification::ObjectChanged, nullptr);
    return found;
}

void SwgCuiChatWindow::Tab::setLastTabId(int id) { s_lastTabId = id; }

void SwgCuiChatWindow::Tab::setTabId(int id)
{
    m_tabId = id;
    if (id >= s_lastTabId)
        s_lastTabId = id;
}

void SwgCuiChatWindow::Tab::clearCharactersCut() { m_charactersCut = 0; }

void SwgCuiChatWindow::Tab::setUserAssignedName(const Unicode::String &str)
{
    if (m_userAssignedName == str)
        return;

    m_userAssignedName = str;
    m_hasUserAssignedName = !str.empty();
    updateName(true);
}

void SwgCuiChatWindow::Tab::saveTabSettings(const std::string &mediatorName, int index) const
{
    CuiChatHost &host = CuiChatHost::get();

    host.settingsSaveInteger(mediatorName, keyFor(s_numChannelsPrefix, index), static_cast<int>(m_channels->size()));
    host.settingsSaveInteger(mediatorName, keyFor(s_tabIdPrefix, index), m_tabId);

    int channelIndex = 0;
    for (ChannelSet::const_iterator it = m_channels->begin(); it != m_channels->end(); ++it, ++channelIndex)
    {
        host.settingsSaveInteger(mediatorName, keyFor(s_channelIdPrefix, index, channelIndex), static_cast<int>(it->type));
        host.settingsSaveData(mediatorName, keyFor(s_channelNamePrefix, index, channelIndex), it->getName());
        host.settingsSaveBoolean(mediatorName, keyFor(s_channelIsPublicPrefix, index, channelIndex), it->getIsPublic());
    }

    host.settingsSaveInteger(mediatorName, keyFor(s_defaultChannelTypePrefix, index), static_cast<int>(m_defaultChannel.type));
    host.settingsSaveData(mediatorName, keyFor(s_defaultChannelNamePrefix, index), m_defaultChannel.getName());
    host.settingsSaveBoolean(mediatorName, keyFor(s_saveUserAssignedNamePrefix, index), m_hasUserAssignedName);
    host.settingsSaveString(mediatorName, keyFor(s_userAssignedNamePrefix, index), m_userAssignedName);

    // the end of the text, at most the configured number of output lines of the average length
    const int bufferSize = ConfigClientUserInterfaceChat::getChatTabOutputAverageCharactersPerLine() * ConfigClientUserInterfaceChat::getChatTabMaxOutputTextLines();
    const int end = static_cast<int>(m_text.size());
    const int begin = std::max(end - bufferSize, 0);
    host.settingsSaveString(mediatorName, keyFor(s_textPrefix, index), m_text.substr(static_cast<size_t>(begin), static_cast<size_t>(end)));
}

void SwgCuiChatWindow::Tab::loadTabSettings(const std::string &mediatorName, int index)
{
    CuiChatHost &host = CuiChatHost::get();

    int tabId = 0;
    if (host.settingsLoadInteger(mediatorName, keyFor(s_tabIdPrefix, index), tabId))
        setTabId(tabId);

    int numChannels = 0;
    if (host.settingsLoadInteger(mediatorName, keyFor(s_numChannelsPrefix, index), numChannels) && 0 < numChannels)
    {
        for (int channelIndex = 0; channelIndex < numChannels; ++channelIndex)
        {
            int type = 0;
            std::string name;
            if (!host.settingsLoadInteger(mediatorName, keyFor(s_channelIdPrefix, index, channelIndex), type))
                Warning("");
            else if (!host.settingsLoadData(mediatorName, keyFor(s_channelNamePrefix, index, channelIndex), name))
                Warning("");
            else
            {
                bool isPublic = true;
                host.settingsLoadBoolean(mediatorName, keyFor(s_channelIsPublicPrefix, index, channelIndex), isPublic);
                if (type != CT_named && !name.empty())
                {
                    const ChannelId cid(static_cast<ChannelType>(type), name, isPublic);
                    addChannel(cid);
                    if (type == CT_chatRoom && isPublic)
                        host.enterChatRoom(name, Unicode::String());
                }
            }
        }
    }

    int defaultChannelType = 0;
    if (!host.settingsLoadInteger(mediatorName, keyFor(s_defaultChannelTypePrefix, index), defaultChannelType))
        Warning("");
    else
    {
        std::string defaultChannelName;
        if (!host.settingsLoadData(mediatorName, keyFor(s_defaultChannelNamePrefix, index), defaultChannelName))
            Warning("");
        else
            setDefaultChannel(ChannelId(static_cast<ChannelType>(defaultChannelType), defaultChannelName));
    }

    bool saveUserAssignedName = true;
    host.settingsLoadBoolean(mediatorName, keyFor(s_saveUserAssignedNamePrefix, index), saveUserAssignedName);
    if (saveUserAssignedName)
    {
        Unicode::String userAssignedName;
        if (host.settingsLoadString(mediatorName, keyFor(s_userAssignedNamePrefix, index), userAssignedName) && !userAssignedName.empty())
            setUserAssignedName(userAssignedName);
    }

    Unicode::String text;
    if (host.settingsLoadString(mediatorName, keyFor(s_textPrefix, index), text))
        m_text = text;
}
