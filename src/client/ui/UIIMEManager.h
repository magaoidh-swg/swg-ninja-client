// UIIMEManager.h -- the interface text boxes use to talk to the input method editor, and the null implementation the UI uses when no IME is installed.
#ifndef SWG_CLIENT_UI_UIIMEMANAGER_H
#define SWG_CLIENT_UI_UIIMEMANAGER_H

#include "UIString.h"

#include <vector>

class UIWidget;

class UIIMEManager
{
public:
    typedef std::vector<UIString> CandidateList;

    virtual ~UIIMEManager() {}
    virtual UIString &GetCompString() = 0;                             // [1]
    virtual unsigned char *GetCompStringAttrs() = 0;                   // [2] one attribute byte per composition character (0 .. 5)
    virtual unsigned int GetCompCaratIndex() = 0;                      // [3]
    virtual CandidateList &GetCandidateList() = 0;                     // [4]
    virtual void SetEnabled(bool enabled) = 0;                         // [5]
    virtual bool GetEnabled() = 0;                                     // [6]
    virtual void SetContextWidget(UIWidget *widget) = 0;               // [7]
    virtual UIWidget *GetContextWidget() = 0;                          // [8]
    virtual int GetSelectedCandidateIndex() = 0;                       // [9]
    virtual int GetSelectedCandidate() = 0;                            // [10]
    virtual int GetNumCandidates() = 0;                                // [11]
    virtual void SetMaxCandidatesPerPage(unsigned int count) = 0;      // [12]
    virtual void ResendCharacter(unsigned short character) = 0;        // [13]
    virtual void SetConsumeEnter(bool consume) = 0;                    // [14]
    virtual bool GetConsumeEnter() = 0;                                // [15]
    virtual bool GetCandidateListOpen() = 0;                           // [16]
};

// no composition, no candidates; remembers the enabled / consume flags
class UINullIMEManager : public UIIMEManager
{
public:
    UINullIMEManager() : mEnabled(false), mConsume(false) {}
    virtual UIString &GetCompString() { return mEmpty; }
    virtual unsigned char *GetCompStringAttrs() { return nullptr; }
    virtual unsigned int GetCompCaratIndex() { return 0; }
    virtual CandidateList &GetCandidateList() { return mCandidates; }
    virtual void SetEnabled(bool enabled) { mEnabled = enabled; }
    virtual bool GetEnabled() { return mEnabled; }
    virtual void SetContextWidget(UIWidget *) {}
    virtual UIWidget *GetContextWidget() { return nullptr; }
    virtual int GetSelectedCandidateIndex() { return 1; }
    virtual int GetSelectedCandidate() { return 1; }
    virtual int GetNumCandidates() { return 0; }
    virtual void SetMaxCandidatesPerPage(unsigned int) {}
    virtual void ResendCharacter(unsigned short) {}
    virtual void SetConsumeEnter(bool consume) { mConsume = consume; }
    virtual bool GetConsumeEnter() { return mConsume; }
    virtual bool GetCandidateListOpen() { return false; }

private:
    CandidateList mCandidates;
    bool mEnabled;
    bool mConsume;
    UIString mEmpty;
};

#endif
