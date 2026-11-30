// SwgCuiNewMacro.h -- the macro editor: a name, the macro text and an icon picked from the icon styles of the UI; Ok creates (or modifies) the macro in the
// ClientMacroManager and saves the macro file.
//
//
// Original layout (sizeof 0xb0): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * (allocated, never connected) | +0x8c UIButton *buttonOk |
//   +0x90 UIButton *buttonCancel | +0x94 UIText *textName | +0x98 UIText *textText | +0x9c UIVolumePage *volumeIcon | +0xa0 UIImage *sampleIcon (the prototype every icon
//   cell is a duplicate of) | +0xa4 std::string the name (ClientMacroManager name, "custom_macro_%04d") of the macro being edited; empty for a new macro.
// The code data names are lower case in this page ("buttonok", "textname", ...): the lookup is case insensitive.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMAND_SWGCUINEWMACRO_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMAND_SWGCUINEWMACRO_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <string>
#include <vector>

class UIButton;
class UIImage;
class UIPage;
class UIText;
class UIVolumePage;
namespace MessageDispatch { class Callback; }

class SwgCuiNewMacro : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiNewMacro(UIPage &page);

    // the page "/skill.newmacro" below `workspacePage` (a null page object is FATAL in the constructor, like the original) -> a new mediator
    static SwgCuiNewMacro *createInto(UIPage &workspacePage);
    static const char *const PagePath;                                  // "/skill.newmacro"

    // the editor takes "<macro name> <user defined name> <icon style name> <colour> <command text>" (whitespace separated, the rest of the string being the
    // text); an empty string resets the editor to a new macro
    void setMacro(const Unicode::String &macro);

    // UIEventCallback -
    virtual void OnButtonPressed(UIWidget *context);

    // the icon sources (statics) -
    // "/styles.icon." + command, social, state, mood, posture, music, ui, faction (the order the constructor pushes them)
    static const std::vector<std::string> &getIconSourcePaths();
    static const char *const IconStyleProperty;                         // "ImageStyleName"

    // the key that removes duplicate icon cells: the canvas and the source rectangle of the style (5 words); is the "less" of the set that holds them
    struct IconKey
    {
        unsigned canvas;
        int left, top, right, bottom;
    };
    static bool iconKeyLess(const IconKey &a, const IconKey &b);          // canvas, left, right, top, bottom

    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIText *getTextName() const { return m_textName; }
    UIText *getTextText() const { return m_textText; }
    UIVolumePage *getVolumeIcon() const { return m_volumeIcon; }
    UIImage *getSampleIcon() const { return m_sampleIcon; }
    const std::string &getEditedMacroName() const { return m_macroName; }

protected:
    virtual ~SwgCuiNewMacro();
    virtual void performActivate();                                     // slot 9 (empty)
    virtual void performDeactivate();                                   // slot 10 (empty)

private:
    SwgCuiNewMacro();
    SwgCuiNewMacro(const SwgCuiNewMacro &);
    SwgCuiNewMacro &operator=(const SwgCuiNewMacro &);

    void fillIconVolume();                                              // the second half of the constructor (icon cells from the style directories)

    MessageDispatch::Callback *m_callback;                              // +0x88
    UIButton *m_buttonOk;                                               // +0x8c "buttonOk"
    UIButton *m_buttonCancel;                                           // +0x90 "buttonCancel"
    UIText *m_textName;                                                 // +0x94 "textName"
    UIText *m_textText;                                                 // +0x98 "textText"
    UIVolumePage *m_volumeIcon;                                         // +0x9c "volumeIcon"
    UIImage *m_sampleIcon;                                              // +0xa0 "sampleIcon"
    std::string m_macroName;                                            // +0xa4
};

#endif
