// ChatLogManager.cpp -- see ChatLogManager.h.
#include "ChatLogManager.h"

#include "ExitChain.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <io.h>
#include <sys/stat.h>
#include <vector>

namespace
{
    bool s_installed = false;
    bool s_enabled = false;
    std::vector<Unicode::String> s_chatText;
    ChatLogManager::Host *s_host = nullptr;

    const size_t cs_maxCachedLineCount = 50;
    const size_t cs_autoFlushMaxCachedLineCount = 1000;

    // the low byte of every character
    std::string toNarrow(const Unicode::String &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i] & 0xff));
        return r;
    }
}

#define SWG_UI_CHATLOG_STRING_ID(name)                                                                                       \
    const StringId &CuiStringIdsChatLog::name()                                                                              \
    {                                                                                                                        \
        static const StringId id("ui", #name);                                                                               \
        return id;                                                                                                           \
    }
SWG_UI_CHATLOG_STRING_ID(chat_log_enabled)
SWG_UI_CHATLOG_STRING_ID(chat_log_disabled)
SWG_UI_CHATLOG_STRING_ID(chat_log_file_size_kb)
SWG_UI_CHATLOG_STRING_ID(chat_log_file_size_mb)
#undef SWG_UI_CHATLOG_STRING_ID

void ChatLogManager::setHost(Host *host) { s_host = host; }
bool ChatLogManager::hasHost() { return s_host != nullptr; }
bool ChatLogManager::isInstalled() { return s_installed; }
size_t ChatLogManager::getCachedLineCount() { return s_chatText.size(); }

// profiles/<login id>/<cluster>/<player network id>_chatlog.txt, empty when the player path is not known
std::string ChatLogManager::getFileName()
{
    std::string result;
    std::string loginId;
    std::string clusterName;
    Unicode::String playerName;
    NetworkId id;
    if (s_host->getPlayerPath(loginId, clusterName, playerName, id))
    {
        result += "profiles/";
        result += loginId;
        result += "/";
        result += clusterName;
        result += "/";
        char text[256];
        std::snprintf(text, sizeof(text), "%s_chatlog.txt", id.getValueString().c_str());
        result += text;
    }
    return result;
}

void ChatLogManager::install()
{
    s_installed = true;
    if (s_host->isChatLoggingConfigured())
        s_enabled = true;
    ExitChain::add(&ChatLogManager::remove, "ChatLogManager::remove", 0, false);
}

void ChatLogManager::remove()
{
    flush();
    s_installed = false;
}

void ChatLogManager::setEnabled(bool enabled)
{
    flush();
    s_enabled = enabled;
}

bool ChatLogManager::isEnabled() { return s_enabled; }

void ChatLogManager::appendLine(const Unicode::String &text)
{
    if (isEnabled() && !text.empty())
    {
        s_chatText.push_back(text);
        if (s_chatText.size() >= cs_maxCachedLineCount)
            flush();
    }
}

void ChatLogManager::gameStart()
{
    const Unicode::String date = s_host->formatDate(s_host->getSystemSeconds());
    char text[256];
    std::snprintf(text, sizeof(text), "Logging In [%s]\n", toNarrow(date).c_str());
    s_chatText.push_back(Unicode::narrowToWide(text));
}

void ChatLogManager::flush()
{
    if (s_chatText.empty())
        return;

    const std::string fileName(getFileName());
    if (!fileName.empty())
    {
        FILE *fp = std::fopen(fileName.c_str(), "a");
        if (fp != nullptr)
        {
            // a new file starts with the UTF-8 byte order mark
            if (_filelength(_fileno(fp)) == 0)
                std::fprintf(fp, "%c%c%c", 0xEF, 0xBB, 0xBF);

            for (std::vector<Unicode::String>::const_iterator it = s_chatText.begin(); it != s_chatText.end(); ++it)
            {
                const Unicode::String printable = s_host->getPrintableText(*it);
                std::string text = Unicode::wideToUTF8(printable);
                for (size_t i = 0; i < text.size(); ++i)
                    if (text[i] == '\n')
                        text[i] = ' ';
                if (!text.empty())
                    std::fprintf(fp, "%s\n", text.c_str());
            }
            std::fclose(fp);
            s_chatText.clear();
        }
    }
    if (s_chatText.size() > cs_autoFlushMaxCachedLineCount)
        s_chatText.clear();
}

void ChatLogManager::showEnabledText()
{
    s_host->sendPrelocalizedChat(s_host->colorSystemMessage(s_host->localize(CuiStringIdsChatLog::chat_log_enabled())));

    const std::string fileName(getFileName());
    if (fileName.empty())
        return;

    struct _stat fileInfo;
    if (_stat(fileName.c_str(), &fileInfo) != 0)
        return;

    char text[256];
    Unicode::String sizeText;
    if (fileInfo.st_size > 0x100000)
    {
        // "%.1f" of size / 1048576 (an exact power of two scale)
        std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(fileInfo.st_size) * (1.0 / 1048576.0));
        sizeText = s_host->processTargetName(CuiStringIdsChatLog::chat_log_file_size_mb(), Unicode::narrowToWide(text));
    }
    else
    {
        std::snprintf(text, sizeof(text), "%d", static_cast<int>(fileInfo.st_size) / 1024);
        sizeText = s_host->processTargetName(CuiStringIdsChatLog::chat_log_file_size_kb(), Unicode::narrowToWide(text));
    }
    s_host->sendPrelocalizedChat(s_host->colorSystemMessage(sizeText));
}

void ChatLogManager::showDisabledText()
{
    s_host->sendPrelocalizedChat(s_host->colorSystemMessage(s_host->localize(CuiStringIdsChatLog::chat_log_disabled())));
}
