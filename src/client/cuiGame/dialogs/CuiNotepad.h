// CuiNotepad.h -- the player's notepad: a text window whose text lives in profiles/<character>/notes.txt (loaded when the window opens, saved when it closes).
//
// File format: a file that starts with the byte 0xFF holds the text as 16 bit units (up to 0x200000 bytes) after that byte, any other file the text in 8 bit characters
// up to 0x100000 bytes on saving, 0x200001 on loading.  Saving writes 8 bit characters unless a character is above 0xFF.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUINOTEPAD_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUINOTEPAD_H

#include "CuiMediator.h"
#include "Unicode.h"

#include <string>

class UIPage;
class UIText;

class CuiNotepad : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiNotepad(UIPage &page);

    UIText *getText() const { return m_text; }

    // profiles/<profile directory>/notes.txt; empty when the host has no profile directory
    static std::string getNotesPath();
    // on an explicit path (the mediator uses getNotesPath)
    static bool loadNotes(const std::string &path, Unicode::String &text);
    static bool saveNotes(const std::string &path, const Unicode::String &text);

protected:
    virtual ~CuiNotepad();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiNotepad();
    CuiNotepad(const CuiNotepad &);
    CuiNotepad &operator=(const CuiNotepad &);

    UIText *m_text;                  // +0x88  "text"
};

#endif
