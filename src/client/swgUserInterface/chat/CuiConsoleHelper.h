// CuiConsoleHelper.h -- the console / chat input helper: pairs a UIText (the output) with a UITextbox (the input) and adds echo, command history (up / down arrow),
// "!" repeat and "^old^new" substitution, tab completion, scroll back (Page Up / Down), the alias recursion guard and the "/pause <seconds>" command list.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_CUICONSOLEHELPER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_CUICONSOLEHELPER_H

#include "CommandParser.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <functional>
#include <list>
#include <set>
#include <string>
#include <utility>
#include <vector>

class CommandParserHistory;
class CuiConsoleHelper;
class UIPage;
class UIText;
class UITextbox;

// the message payload of OutputGenerated: the helper, the text just produced (by reference) and the "processed" flag a receiver sets to claim the text
// (the helper then does not append it to its own output).  Layout: +0 helper  +4 text  +8 bool processed.
class CuiConsoleHelperOutputGenerated
{
public:
    CuiConsoleHelperOutputGenerated(const CuiConsoleHelper &_helper, const Unicode::String &_str) : helper(_helper), str(_str), processed(false) {}
    const CuiConsoleHelper &helper;
    const Unicode::String &str;
    mutable bool processed;

private:
    CuiConsoleHelperOutputGenerated(const CuiConsoleHelperOutputGenerated &);
    CuiConsoleHelperOutputGenerated &operator=(const CuiConsoleHelperOutputGenerated &);
};

// the pre-processing parser the helper hands every line to (vtable: [0] parse, [1] tabCompleteToken, [2] destructor)
class CuiConsoleHelperParserStrategy
{
public:
    virtual bool parse(const Unicode::String &str, Unicode::String &result) const = 0;
    virtual bool tabCompleteToken(const Unicode::String &str, size_t tokenPos, std::vector<Unicode::String> &results, size_t &tokenStart, size_t &tokenEnd) const = 0;
    virtual ~CuiConsoleHelperParserStrategy() {}
};

// the alias handler interface (the helper owns the one that re-enters processInput)
class CuiAliasHandler
{
public:
    virtual int handleAlias(const Unicode::String &str, Unicode::String &result) = 0;
    virtual ~CuiAliasHandler() {}
};

class CuiConsoleHelper : public UIEventCallback
{
public:
    struct Messages
    {
        struct OutputGenerated
        {
            typedef CuiConsoleHelperOutputGenerated Payload;
        };
    };
    typedef MessageDispatch::Transceiver<const CuiConsoleHelperOutputGenerated &, Messages::OutputGenerated> OutputGeneratedTransceiver;
    static OutputGeneratedTransceiver &getOutputGeneratedTransceiver();          // the static transceiver

    struct Host
    {
        // CuiSystemMessageManager::sendFakeSystemMessage(text, false)
        std::function<void(const Unicode::String &text)> sendFakeSystemMessage;
        // CuiSoundManager::play (the sound names "negative", "increment_big", "increment_small")
        std::function<void(const std::string &soundName)> playSound;
    };
    static Host &host();
    static void resetHost();

    CuiConsoleHelper(UIPage &containerPage, UIText &text, UITextbox &textbox, const CuiConsoleHelperParserStrategy *strategy, CommandParserHistory *history);
    virtual ~CuiConsoleHelper();

    void setMaxOutputTextLines(int newLines);
    int getMaxOutputTextLines() const { return m_maxOutputTextLines; }

    static void update(float deltaTimeSecs);                                     // the paused commands of the active helper

    bool processInput(const Unicode::String &istr, std::set<Unicode::String> &recursionCheckStack, bool addToHistory = true);
    bool processCurrentInput(bool addToHistory = true);
    bool processEscape();
    int appendOutputText(Unicode::String result, bool notify = true);            // answers the number of pixels trimmed from the top
    static void getAppendableText(const Unicode::String &current, Unicode::String &str);
    void setOutputText(const Unicode::String &str);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnTextboxChanged(UIWidget *context);                            // the inline "remember what was typed" (slot 14)

    bool getEcho() const { return m_echo; }
    void setEcho(bool b) { m_echo = b; }
    static Unicode::unicode_char_t getStopChar() { return ms_stopChar; }
    static Unicode::unicode_char_t getRepeatChar() { return ms_repeatChar; }
    static Unicode::unicode_char_t getSubstituteChar() { return ms_substituteChar; }

    void setAlwaysProcessEscape(bool b) { m_alwaysProcessEscape = b; }

    int getScrolledToCharacter(bool &isAtEnd) const;
    void scrollToCharacter(int c);
    void scrollToBottom();

    CuiAliasHandler &getAliasHandler();

    void setEscapeErasesInput(bool b) { m_escapeErasesInput = b; }
    void setEatEnterMessageOnInput(bool b) { m_eatEnterMessageOnInput = b; }

    void setInputText(const Unicode::String &input);
    const Unicode::String &getInputText() const;
    UIText &getOutputTextObject() { return m_outputText; }

    void cursorMove(int distance, bool words);
    void cursorGotoEnd(int direction);
    void historyTraverse(int distance);
    void commandComplete();
    void performBackspaceKey();
    void performDeleteKey();

    static int dumpPausedCommands();                                             // clears the list; answers how many there were

    static void setActiveConsoleHelper(CuiConsoleHelper *consoleHelper) { s_cuiConsoleHelper = consoleHelper; }
    static CuiConsoleHelper *getActiveConsoleHelper() { return s_cuiConsoleHelper; }

    static std::set<Unicode::String> &getRecurseStackForCommandBeingParsed();
    static size_t getPausedCommandCount();                                       // test support: the size of the list
    static std::vector<std::pair<float, Unicode::String> > getPausedCommandsForTest();   // test support: { remaining seconds, line } of the list

private:
    CuiConsoleHelper();
    CuiConsoleHelper(const CuiConsoleHelper &);
    CuiConsoleHelper &operator=(const CuiConsoleHelper &);

    bool processInputLine(const Unicode::String &line);

    class AliasHandler;
    friend class AliasHandler;

    UIPage &m_containerPage;                                                      // +04
    UIText &m_outputText;                                                         // +08
    UITextbox &m_inputTextbox;                                                    // +0c
    Unicode::String m_curInputString;                                             // +10
    bool m_inHistory;                                                             // +1c
    int m_maxOutputTextLines;                                                     // +20
    const CuiConsoleHelperParserStrategy *m_parserStrategy;                       // +24
    CommandParserHistory *m_history;                                              // +28
    bool m_echo;                                                                  // +2c
    bool m_alwaysProcessEscape;                                                   // +2d
    AliasHandler *m_aliasHandler;                                                 // +30
    bool m_escapeErasesInput;                                                     // +34
    bool m_eatEnterMessageOnInput;                                                // +35

    static Unicode::unicode_char_t ms_stopChar;
    static Unicode::unicode_char_t ms_repeatChar;
    static Unicode::unicode_char_t ms_substituteChar;
    static CuiConsoleHelper *s_cuiConsoleHelper;
};

#endif
