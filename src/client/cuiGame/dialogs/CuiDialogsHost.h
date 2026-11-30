// CuiDialogsHost.h -- what the generic dialogs of this library (CuiBackdrop, CuiColorPicker, CuiHueObject, CuiNotepad, CuiTransition, CuiConversationMenu) need from
// the rest of the client and that no reconstructed package provides yet: the customization variables of a tangible object, the volume page widget, the sound and scene
// of the transition / backdrop, the camera of the conversation menu and the player's profile directory.
//
// Same convention as the Host classes of the earlier packages (SwgCuiCharacterHost, CuiManagersHost): every method has a default that logs "UNIMPLEMENTED: ..." once and
// answers neutrally; the executable (or a test) installs a host with CuiDialogsHost::setHost.  The original function behind every method is named.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSHOST_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSHOST_H

#include "NetworkId.h"
#include "UITypes.h"

#include <string>
#include <vector>

class UIPage;
class UIWidget;
class Object;

// A palette customization variable (PaletteColorCustomizationVariable) of an object, found by name.  vtable +0x1c getValue, +0x20 setValue, +0x24 getRange; the
// palette is PaletteArgb (entry count, entry).
class CuiPaletteVariable
{
public:
    virtual ~CuiPaletteVariable() {}
    virtual int getValue() const = 0;
    virtual void setValue(int value) = 0;
    virtual void getRange(int &minimum, int &maximum) const = 0;
    virtual int getPaletteEntryCount() const = 0;
    virtual UIColor getPaletteEntry(int index) const = 0;
    virtual std::string getPaletteName() const { return std::string(); }
};

class CuiDialogsHost
{
public:
    virtual ~CuiDialogsHost() {}

    static CuiDialogsHost &get();
    static void setHost(CuiDialogsHost *host);       // nullptr: the neutral default host again
    static void unimplemented(const char *what);     // logs once per text

    // customization (CuiColorPicker, CuiHueObject)
    // TangibleObject::fetchCustomizationData + CustomizationData::findVariable of the object's variable `fullName` (the callers try the plain name
    // "/shared_owner/" + name and "/private/" + name, see CuiColorPicker::findVariable); null when the object or the variable does not exist.  The caller deletes the result.
    virtual CuiPaletteVariable *findPaletteVariable(const NetworkId &object, const std::string &fullName);
    // Original operates on Object*, including locally-created preview objects with no NetworkId.
    virtual CuiPaletteVariable *findPaletteVariable(const Object &object, const std::string &fullName);
    // `found` distinguishes an absent variable from an existing non-palette
    // variable: the original stops searching before performing its palette cast.
    virtual CuiPaletteVariable *findPaletteVariable(const NetworkId &object, const std::string &fullName, bool &found);
    virtual CuiPaletteVariable *findPaletteVariable(const Object &object, const std::string &fullName, bool &found);

    // CuiVolumePage (UIVolumePage; no reconstructed widget yet)
    virtual int volumePageGetSelectedIndex(UIWidget &volumePage);
    virtual void volumePageSetSelectedIndex(UIWidget &volumePage, int index);
    virtual void volumePageSetCellSize(UIWidget &volumePage, const UISize &cellSize);
    virtual void volumePageSetCellPadding(UIWidget &volumePage, const UISize &padding);
    virtual void volumePageGetItems(UIWidget &volumePage, std::vector<UIWidget *> &out);       // vtable +0x50 (the swatch widgets in order)
    virtual void volumePageUpdateLayout(UIWidget &volumePage);                                 // vtable +0x68 (Link)

    // CuiNotepad (the file under profiles/)
    // the first output of the player profile query (the directory name below profiles/ of the current character); false when there is no character
    virtual bool getProfileDirectoryName(std::string &out);

    // CuiTransition / CuiBackdrop
    virtual void playSound(const std::string &soundFile);                                      // SoundManager::playSound2D
    virtual void transitionNotify(const char *what);                                           // music volume fade

    // CuiBackdrop::SceneRenderer: the frame the scene was last drawn in and the frame time (Clock::frameTime)
    virtual int getFrameNumber();
    virtual float getFrameTime();

    // CuiConversationMenu -
    enum ConversationAnchorStatus { CAS_onScreen, CAS_offScreen, CAS_noObject, CAS_notInWorld };
    // The two projections: the head of the conversation partner (CuiObjectTextManager head point, its height scaled by 1.05, into the camera space of
    // `camera`, Camera::projectInCameraSpace) gives (x1, y1); the point at 0.75 of that height above the object origin gives (x2, y2).  CAS_noObject: the object is
    // gone; CAS_notInWorld: Object vtable +0x74 answered true; CAS_offScreen: one of the projections failed.
    virtual ConversationAnchorStatus getConversationAnchor(const NetworkId &target, const void *camera, float &x1, float &y1, float &x2, float &y2);
    virtual bool canSeeTarget(const NetworkId &target);

private:
    CuiDialogsHost &operator=(const CuiDialogsHost &);
};

#endif
