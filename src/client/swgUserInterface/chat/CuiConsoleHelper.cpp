// CuiConsoleHelper.cpp -- see CuiConsoleHelper.h.
#include "CuiConsoleHelper.h"

#include "CommandParserHistory.h"
#include "CuiChatExternals.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdlib>

namespace
{
    typedef Unicode::String String_t;
    typedef Unicode::unicode_char_t UChar;

    CuiConsoleHelper::Host s_host;

    // "/pause "
    const String_t &pauseString()
    {
        static const String_t s = Unicode::narrowToWide("/pause ");
        return s;
    }

    // the paused commands { remaining seconds, command line } with the recursion stack that was active when the pause started
    struct PausedCommand
    {
        float time;
        String_t line;
        std::set<String_t> recursion;
    };
    std::list<PausedCommand> s_pausedCommands;

    // the recursion stack of the command being parsed
    std::set<String_t> s_currentCommandBeingParsed;

    void unimplemented(const char *what) { CuiChatExternals::unimplemented(what); }

    void sendFakeSystemMessage(const String_t &text)
    {
        if (s_host.sendFakeSystemMessage)
            s_host.sendFakeSystemMessage(text);
        else
            unimplemented("CuiConsoleHelper: CuiSystemMessageManager::sendFakeSystemMessage");
    }

    void playSound(const char *name)
    {
        if (s_host.playSound)
            s_host.playSound(name);
        else
            unimplemented("CuiConsoleHelper: CuiSoundManager::play");
    }

    String_t wide(const char *s) { return Unicode::narrowToWide(s); }

    // tolower of the C runtime: ASCII only
    UChar lower(UChar c) { return (c >= 'A' && c <= 'Z') ? static_cast<UChar>(c + ('a' - 'A')) : c; }
}

CuiConsoleHelper::Host &CuiConsoleHelper::host() { return s_host; }
void CuiConsoleHelper::resetHost() { s_host = Host(); }

CuiConsoleHelper::OutputGeneratedTransceiver &CuiConsoleHelper::getOutputGeneratedTransceiver()
{
    static OutputGeneratedTransceiver transceiver;
    return transceiver;
}

Unicode::unicode_char_t CuiConsoleHelper::ms_stopChar = '.';
Unicode::unicode_char_t CuiConsoleHelper::ms_repeatChar = '!';
Unicode::unicode_char_t CuiConsoleHelper::ms_substituteChar = '^';
CuiConsoleHelper *CuiConsoleHelper::s_cuiConsoleHelper = nullptr;

// the alias handler re-enters processInput; success is ERR_SUCCESS (1), failure ERR_NO_HANDLER (6)
class CuiConsoleHelper::AliasHandler : public CuiAliasHandler
{
public:
    explicit AliasHandler(CuiConsoleHelper &helper) : m_helper(helper) {}
    virtual int handleAlias(const Unicode::String &str, Unicode::String &)
    {
        return m_helper.processInput(str, CuiConsoleHelper::getRecurseStackForCommandBeingParsed(), true) ? CommandParser::ERR_SUCCESS : CommandParser::ERR_NO_HANDLER;
    }

private:
    AliasHandler(const AliasHandler &);
    AliasHandler &operator=(const AliasHandler &);
    CuiConsoleHelper &m_helper;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiAliasHandler &CuiConsoleHelper::getAliasHandler() { return *m_aliasHandler; }

CuiConsoleHelper::CuiConsoleHelper(UIPage &containerPage, UIText &text, UITextbox &textbox, const CuiConsoleHelperParserStrategy *strategy, CommandParserHistory *history) :
    UIEventCallback(),
    m_containerPage(containerPage),
    m_outputText(text),
    m_inputTextbox(textbox),
    m_curInputString(),
    m_inHistory(false),
    m_maxOutputTextLines(1500),
    m_parserStrategy(strategy),
    m_history(history),
    m_echo(true),
    m_alwaysProcessEscape(false),
    m_aliasHandler(nullptr),
    m_escapeErasesInput(true),
    m_eatEnterMessageOnInput(true)
{
    m_containerPage.AddCallback(this);
    m_outputText.SetPreLocalized(true);
    textbox.SetLocalText(Unicode::String());
    m_aliasHandler = new AliasHandler(*this);
    m_outputText.SetMaxLines(3000);
    m_outputText.SetMaxLength(0x8000);
}

CuiConsoleHelper::~CuiConsoleHelper()
{
    m_containerPage.RemoveCallback(this);
    m_parserStrategy = nullptr;
    m_history = nullptr;
    delete m_aliasHandler;
    m_aliasHandler = nullptr;
    if (s_cuiConsoleHelper == this)
        s_cuiConsoleHelper = nullptr;
}

void CuiConsoleHelper::setMaxOutputTextLines(int newLines)
{
    m_maxOutputTextLines = newLines;
    m_outputText.SetMaxLines(newLines * 2);
}

void CuiConsoleHelper::OnTextboxChanged(UIWidget *)
{
    if (!m_inHistory)
        m_inputTextbox.GetLocalText(m_curInputString);
}

// The 2005 function has no append mode: a trailing newline of `str` is always cut, and a newline is put in front of it when the current text does not end
void CuiConsoleHelper::getAppendableText(const Unicode::String &current, Unicode::String &str)
{
    if (!str.empty() && str[str.size() - 1] == '\n')
        str.erase(str.size() - 1);
    if (!current.empty() && current[current.size() - 1] != '\n')
        str.insert(static_cast<size_t>(0), static_cast<size_t>(1), static_cast<UChar>('\n'));
}

int CuiConsoleHelper::appendOutputText(Unicode::String result, bool notify)
{
    UIPoint oldScrollLocation = m_outputText.GetScrollLocation();
    UISize oldScrollExtent;
    m_outputText.GetScrollExtent(oldScrollExtent);
    const bool wasAtBottom = oldScrollLocation.y + m_outputText.GetHeight() >= oldScrollExtent.y;

    String_t current = m_outputText.GetLocalText();
    getAppendableText(current, result);

    if (!notify)
        m_outputText.AppendLocalText(result);
    else
    {
        const CuiConsoleHelperOutputGenerated payload(*this, result);
        getOutputGeneratedTransceiver().emitMessage(payload);
        if (!payload.processed)
            m_outputText.AppendLocalText(result);
    }

    int trimLength = 0;
    const int outputTextLines = m_outputText.GetLineCount();
    if (outputTextLines > m_maxOutputTextLines)
    {
        UISize extentBeforeTrim;
        m_outputText.GetScrollExtent(extentBeforeTrim);
        m_outputText.RemoveLeadingLines(outputTextLines - m_maxOutputTextLines);
        UISize extentAfterTrim;
        m_outputText.GetScrollExtent(extentAfterTrim);
        trimLength = extentAfterTrim.y - extentBeforeTrim.y;
    }

    if (wasAtBottom)
        scrollToBottom();
    else
    {
        oldScrollLocation.y += trimLength;
        m_outputText.ScrollToPoint(oldScrollLocation);
    }
    return trimLength;
}

void CuiConsoleHelper::setOutputText(const Unicode::String &str)
{
    UIPoint oldScrollLocation = m_outputText.GetScrollLocation();
    UISize oldScrollExtent;
    m_outputText.GetScrollExtent(oldScrollExtent);
    const bool wasAtBottom = oldScrollLocation.y + m_outputText.GetHeight() >= oldScrollExtent.y;

    m_outputText.SetLocalText(String_t());
    const int trimLength = appendOutputText(str, false);
    if (!wasAtBottom)
    {
        oldScrollLocation.y += trimLength;
        m_outputText.ScrollToPoint(oldScrollLocation);
    }
}

bool CuiConsoleHelper::processInput(const Unicode::String &istr, std::set<Unicode::String> &recursionCheckStack, bool addToHistory)
{
    if (istr.empty())
        return false;

    // the alias recursion guard: the line is already being executed (case insensitive compare, StrEqualsNoCaseSet)
    for (std::set<String_t>::const_iterator it = recursionCheckStack.begin(); it != recursionCheckStack.end(); ++it)
    {
        const String_t &running = *it;
        bool same = running.size() == istr.size();
        for (size_t i = 0; same && i < istr.size(); ++i)
            same = lower(running[i]) == lower(istr[i]);
        if (same)
        {
            sendFakeSystemMessage(wide("Alias recursion guard hit.  Stopping alias execution."));
            return false;
        }
    }

    s_currentCommandBeingParsed = recursionCheckStack;

    if (m_history && addToHistory)
        m_history->push(istr);

    const String_t str = istr;
    static const String_t separators(1, static_cast<UChar>('\n'));
    bool retval = false;
    bool pauseFound = false;
    String_t pauseLine;
    float pauseTime = 0.0f;
    size_t pos = 0;
    size_t endpos = 0;
    String_t line;

    while (Unicode::getFirstToken(str, pos, endpos, line, separators.c_str()))
    {
        CommandParser::StringVector_t sv;
        CommandParser::chopInputStrings(line, sv);

        for (CommandParser::StringVector_t::const_iterator it = sv.begin(); it != sv.end(); ++it)
        {
            const String_t &cmd = *it;

            if (!pauseFound)
            {
                // "/pause <seconds>" (case insensitive prefix compare over the length of "/pause ")
                const size_t pauseLen = pauseString().size();
                bool isPause = pauseLen != 0 && !cmd.empty() && cmd.size() >= pauseLen;
                for (size_t i = 0; isPause && i < pauseLen; ++i)
                    isPause = lower(pauseString()[i]) == lower(cmd[i]);
                if (isPause)
                {
                    pauseFound = true;
                    const String_t timeStr = cmd.substr(pauseLen);
                    pauseTime = static_cast<float>(std::atof(Unicode::wideToNarrow(timeStr).c_str()));
                    retval = true;
                    continue;
                }
            }

            if (pauseFound)
            {
                if (!pauseLine.empty() && pauseLine[pauseLine.size() - 1] != '\n')
                    pauseLine.push_back(static_cast<UChar>(';'));
                pauseLine += cmd;
            }
            else if (!cmd.empty() && cmd != wide(" "))
                retval = processInputLine(cmd) || retval;
        }

        if (pauseFound && !pauseLine.empty())
            pauseLine.push_back(static_cast<UChar>('\n'));

        if (endpos == String_t::npos)
            break;
        pos = endpos + 1;
    }

    if (pauseFound && !pauseLine.empty())
    {
        recursionCheckStack.insert(istr);
        PausedCommand paused;
        paused.time = pauseTime;
        paused.line = pauseLine;
        paused.recursion = recursionCheckStack;
        s_pausedCommands.push_back(paused);
    }
    return retval;
}

bool CuiConsoleHelper::processCurrentInput(bool addToHistory)
{
    String_t istr;
    m_inputTextbox.GetLocalText(istr);
    std::set<String_t> stack;
    const bool retval = processInput(istr, stack, addToHistory);

    m_curInputString.clear();
    m_inputTextbox.SetLocalText(m_curInputString);
    scrollToBottom();
    return retval && m_eatEnterMessageOnInput;
}

bool CuiConsoleHelper::processInputLine(const Unicode::String &line)
{
    String_t istr = Unicode::getTrim(line);                                              // all-whitespace input comes back unchanged
    m_inHistory = false;

    if (istr.empty())
    {
        if (m_history)
            m_history->resetIndex();
        return false;
    }

    String_t result;

    // echo the raw command
    if (m_echo)
        result += wide("\\#ffffff > \\#888888") + istr + wide("\\#ffffff\n");

    bool ok = true;

    if (!m_parserStrategy)
        result += wide("CuiConsoleHelper::ParserStrategy is null, no parsing available.\n");
    else
    {

        if (istr[0] == ms_repeatChar && m_history)
        {
            // "!": repeat the last command, or the last one that starts with the token
            size_t argsPos = 1;
            String_t token;
            if (istr.size() < 2 || Unicode::isWhitespace(istr[1]))
            {
                if (!m_history->front(token))
                {
                    result += wide(" :: Nothing in history.\n");
                    ok = false;
                }
            }
            else if (!Unicode::getFirstToken(istr, 1, argsPos, token))
            {
                result += wide(" :: Unable to parse repeat regexp.\n");
                ok = false;
            }
            else
            {
                const String_t abbreviation = token;
                if (!m_history->getHistoryCommandByAbbrev(abbreviation, token))
                {
                    result += wide(" :: Could not find history match for: '") + token;
                    result.append(1, static_cast<UChar>('\''));
                    result.append(1, static_cast<UChar>('\n'));
                    ok = false;
                }
            }
            if (ok)
            {
                istr = argsPos < istr.size() ? istr.substr(argsPos) : String_t();
                istr = token + istr;
            }
        }
        else if (istr[0] == ms_substituteChar && m_history)
        {
            // "^old^new": substitute in the last command
            size_t argsPos = 1;
            String_t token;
            String_t lastCmd;
            if (!m_history->front(lastCmd))
            {
                result += wide(" :: Nothing in history.\n");
                ok = false;
            }
            else if (istr.size() < 2 || Unicode::isWhitespace(istr[1]) || !Unicode::getFirstToken(istr, 1, argsPos, token))
            {
                result += wide(" :: Expected token(s) after substitution character.\n");
                ok = false;
            }
            else
            {
                String_t secondArg;
                const size_t secondPos = token.find(ms_substituteChar);
                if (secondPos < token.size())
                {
                    if (secondPos < token.size() - 1)
                        secondArg = token.substr(secondPos + 1);
                    token = token.substr(0, secondPos);
                }

                const size_t tokenLen = token.size();
                size_t findPos = 0;
                bool found = false;
                if (!token.empty() && !lastCmd.empty())
                {
                    for (;;)
                    {
                        findPos = lastCmd.find(token, findPos);
                        if (findPos >= lastCmd.size())
                            break;
                        lastCmd.replace(findPos, tokenLen, secondArg);
                        findPos += secondArg.size();
                        found = true;
                        if (findPos >= lastCmd.size())
                            break;
                    }
                }

                if (!found)
                {
                    result += wide(" :: No instances of substitution token '") + token;
                    result += wide("' found in last command '") + lastCmd;
                    result.append(1, static_cast<UChar>('\''));
                    result.append(1, static_cast<UChar>('\n'));
                    ok = false;
                }
                else
                {
                    istr = argsPos < istr.size() ? istr.substr(argsPos) : String_t();
                    istr = lastCmd + istr;
                }
            }
        }

        if (ok && !m_parserStrategy->parse(istr, result))                                // vtable [0]
            result += wide("CuiConsoleHelper::ParserStrategy parsing failed.\n");
    }

    if (!result.empty())
        appendOutputText(result, true);
    return true;
}

bool CuiConsoleHelper::processEscape()
{
    String_t istr;
    m_inputTextbox.GetLocalText(istr);
    bool retval = false;
    if (!istr.empty() && m_escapeErasesInput)
    {
        m_curInputString.clear();
        m_inputTextbox.SetLocalText(m_curInputString);
        retval = true;
    }
    if (m_history)
        m_history->resetIndex();
    m_inHistory = false;
    return retval || m_alwaysProcessEscape;
}

bool CuiConsoleHelper::OnMessage(UIWidget *, const UIMessage &msg)
{
    if (msg.Type == UIMessage::Character)
        m_inputTextbox.SetFocus();
    if (msg.IsUndoCommand())
        m_inputTextbox.SetFocus();
    if (msg.IsPasteCommand())
    {
        m_outputText.ClearSelection();
        m_inputTextbox.SetFocus();
    }

    if (msg.Type != UIMessage::KeyDown)
        return true;

    if (msg.Keystroke == UIMessage::UpArrow)
    {
        m_inputTextbox.SetFocus();
        historyTraverse(-1);
        return true;
    }
    if (msg.Keystroke == UIMessage::DownArrow)
    {
        m_inputTextbox.SetFocus();
        historyTraverse(1);
        return false;
    }
    if (msg.Keystroke == UIMessage::Escape)
    {
        if (m_outputText.IsSelected())
        {
            if (m_outputText.ClearSelection())
            {
                m_inputTextbox.SetFocus();
                return false;
            }
        }
        return !processEscape();
    }
    if (msg.Keystroke == UIMessage::Enter)
    {
        m_inputTextbox.SetFocus();
        return !processCurrentInput(true);
    }
    if (msg.Keystroke == UIMessage::Tab)
    {
        m_inputTextbox.SetFocus();
        // (the original tests two bytes of the modifier block: the alt keys)
        if (!msg.Modifiers.isAltDown())
        {
            commandComplete();
            return false;
        }
        return true;
    }
    if (msg.Keystroke == UIMessage::PageDown)
    {
        m_inputTextbox.SetFocus();
        UISize pageSize, lineSize, extent;
        UIPoint location = m_outputText.GetScrollLocation();
        m_outputText.GetScrollSizes(pageSize, lineSize);                                 // vtable +0x90
        m_outputText.GetScrollExtent(extent);                                            // vtable +0x8c
        const long minY = extent.y - pageSize.y;
        if (location.y == minY)
            playSound("negative");
        else
        {
            location.y += pageSize.y;
            location.y = std::min(minY, static_cast<long>(location.y));
            m_outputText.ScrollToPoint(location);
        }
        return false;
    }
    if (msg.Keystroke == UIMessage::PageUp)
    {
        m_inputTextbox.SetFocus();
        UIPoint location = m_outputText.GetScrollLocation();
        if (location.y == 0)
            playSound("negative");
        else
        {
            UISize pageSize, lineSize;
            m_outputText.GetScrollSizes(pageSize, lineSize);
            location.y -= pageSize.y;
            location.y = std::max(static_cast<long>(0), static_cast<long>(location.y));
            m_outputText.SetScrollLocation(location);                                    // vtable +0x84
        }
        return false;
    }
    return true;
}

int CuiConsoleHelper::getScrolledToCharacter(bool &isAtEnd) const
{
    const UIPoint &scrollLocation = m_outputText.GetScrollLocation();
    const long scrollToVertical = scrollLocation.y + m_outputText.GetHeight();
    UISize extent;
    m_outputText.GetScrollExtent(extent);
    if (extent.y <= scrollToVertical)
        isAtEnd = true;
    return m_outputText.GetCharacterFromLocation(scrollLocation);
}

void CuiConsoleHelper::scrollToCharacter(int c)
{
    const UIPoint point = m_outputText.FindCaratPos(c);
    m_outputText.ScrollToPoint(point);
}

// the layout is marked dirty and the text scrolled to its end (UIWidget: the location (0, extent.y - height))
void CuiConsoleHelper::scrollToBottom()
{
    m_outputText.MarkLayoutDirty();
    UISize extent;
    m_outputText.GetScrollExtent(extent);
    m_outputText.SetScrollLocation(UIPoint(0, extent.y - m_outputText.GetHeight()));
}

void CuiConsoleHelper::setInputText(const Unicode::String &input) { m_inputTextbox.SetLocalText(input); }

const Unicode::String &CuiConsoleHelper::getInputText() const { return m_inputTextbox.GetLocalText(); }

void CuiConsoleHelper::cursorMove(int distance, bool words)
{
    if (distance > 0)
    {
        while (distance--)
        {
            if (words)
                m_inputTextbox.MoveCaratRightOneWord();
            else
                m_inputTextbox.MoveCaratRight();
        }
    }
    else if (distance < 0)
    {
        while (distance++)
        {
            if (words)
                m_inputTextbox.MoveCaratLeftOneWord();
            else
                m_inputTextbox.MoveCaratLeft();
        }
    }
}

void CuiConsoleHelper::cursorGotoEnd(int direction)
{
    if (direction > 0)
        m_inputTextbox.MoveCaratToEndOfLine();
    else if (direction < 0)
        m_inputTextbox.MoveCaratToStartOfLine();
}

void CuiConsoleHelper::historyTraverse(int distance)
{
    if (!m_history)
        return;
    String_t s;
    bool ok = false;
    if (distance > 0)
    {
        while (distance--)
        {
            if (m_history->forward(s))
            {
                m_inHistory = true;
                ok = true;
            }
            else if (m_inHistory)
            {
                m_inHistory = false;
                s = m_curInputString;
                ok = true;
                break;
            }
            else
            {
                playSound("negative");
                break;
            }
        }
    }
    else if (distance < 0)
    {
        while (distance++)
        {
            if (m_history->back(s))
            {
                m_inHistory = true;
                ok = true;
            }
            else
            {
                playSound("negative");
                break;
            }
        }
    }
    if (ok)
    {
        m_inputTextbox.SetLocalText(s);
        m_inputTextbox.MoveCaratToEndOfLine();
        playSound("increment_big");
    }
}

void CuiConsoleHelper::commandComplete()
{
    if (!m_parserStrategy)
    {
        appendOutputText(wide(" :: No Console Parser available!\n"), true);
        return;
    }

    String_t istr;
    m_inputTextbox.GetLocalText(istr);
    std::vector<String_t> resultList;
    size_t tokenStart = 0;
    size_t tokenEnd = 0;
    const size_t caratPos = static_cast<size_t>(m_inputTextbox.GetCaratIndex());

    if (!m_parserStrategy->tabCompleteToken(istr, caratPos, resultList, tokenStart, tokenEnd))     // vtable [1]
        return;

    if (resultList.size() == 1)
    {
        const String_t token = resultList.front();
        istr.replace(tokenStart, tokenEnd - tokenStart, token);
        if (istr.size() <= tokenStart + token.size())
            istr.append(1, static_cast<UChar>(' '));
        m_inputTextbox.SetLocalText(istr);
        // move the carat one space past the token (an int loop count in the binary)
        int diff = static_cast<int>(token.size() + tokenStart) - static_cast<int>(caratPos) + 1;
        while (diff-- > 0)
            m_inputTextbox.MoveCaratRight();
    }
    else if (resultList.empty())
    {
        appendOutputText(wide(" :: No matches.\n"), true);
        playSound("negative");
    }
    else
    {
        playSound("increment_small");
        String_t output = wide(" :: Possible completions:");
        String_t commonStr;
        const String_t textColor = wide("\\#aaffff");
        bool found = false;
        for (size_t n = 0; n < resultList.size(); ++n)
        {
            const String_t &str = resultList[n];
            output.append(1, static_cast<UChar>('\n'));
            output.append(8, static_cast<UChar>(' '));
            output += textColor + str;
            if (!found)
            {
                commonStr = str;
                found = true;
            }
            else
            {
                const size_t size = std::min(commonStr.size(), str.size());
                for (size_t i = 0; i < size; ++i)
                {
                    if (lower(commonStr[i]) != lower(str[i]))
                    {
                        commonStr = commonStr.substr(0, i);
                        break;
                    }
                }
            }
        }

        if (!commonStr.empty())
        {
            istr.replace(tokenStart, tokenEnd - tokenStart, commonStr);
            m_inputTextbox.SetLocalText(istr);
            int diff = static_cast<int>(commonStr.size() + tokenStart) - static_cast<int>(caratPos) + 1;
            while (diff-- > 0)
                m_inputTextbox.MoveCaratRight();
        }
        output += wide("\\#ffffff");
        appendOutputText(output, true);
    }
}

void CuiConsoleHelper::performBackspaceKey() { m_inputTextbox.performBackspaceKey(true, false); }
void CuiConsoleHelper::performDeleteKey() { m_inputTextbox.performDeleteKey(true, false); }

// the paused commands of the active helper count down; a finished one is executed (without a history entry) and removed
void CuiConsoleHelper::update(float deltaTimeSecs)
{
    if (!s_cuiConsoleHelper)
        return;
    // The loop is the binary's, quirks included: the list is circular (the sentinel's successor is the first node), a finished command runs while its node is still linked and
    // the node is then unlinked, and the step to the next node is taken from the node that FOLLOWED the finished one -- so the node right after a finished command is skipped
    // (it does not count down in this pass), and when the finished node was the last one the walk continues with the first node again.
    std::list<PausedCommand>::iterator it = s_pausedCommands.begin();
    if (it == s_pausedCommands.end())
        return;
    do
    {
        it->time -= deltaTimeSecs;
        std::list<PausedCommand>::iterator current = it;
        if (it->time <= 0.0f)
        {
            s_cuiConsoleHelper->processInput(it->line, it->recursion, false);        // the node's own line and recursion stack
            current = s_pausedCommands.erase(it);
        }
        if (current == s_pausedCommands.end())
            it = s_pausedCommands.begin();
        else
        {
            it = current;
            ++it;
        }
    } while (it != s_pausedCommands.end());
}

std::set<Unicode::String> &CuiConsoleHelper::getRecurseStackForCommandBeingParsed() { return s_currentCommandBeingParsed; }

int CuiConsoleHelper::dumpPausedCommands()
{
    const int size = static_cast<int>(s_pausedCommands.size());
    s_pausedCommands.clear();
    return size;
}

size_t CuiConsoleHelper::getPausedCommandCount() { return s_pausedCommands.size(); }

std::vector<std::pair<float, Unicode::String> > CuiConsoleHelper::getPausedCommandsForTest()
{
    std::vector<std::pair<float, Unicode::String> > result;
    for (std::list<PausedCommand>::const_iterator it = s_pausedCommands.begin(); it != s_pausedCommands.end(); ++it)
        result.push_back(std::make_pair(it->time, it->line));
    return result;
}
