// CuiDialogsHost.cpp -- see CuiDialogsHost.h.  The default host answers neutrally and reports every use as UNIMPLEMENTED once.
#include "CuiDialogsHost.h"
#include "Object.h"

#include <cstdio>
#include <set>

namespace
{
    CuiDialogsHost *s_host = nullptr;
}

void CuiDialogsHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void CuiDialogsHost::setHost(CuiDialogsHost *host) { s_host = host; }

CuiDialogsHost &CuiDialogsHost::get()
{
    static CuiDialogsHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

CuiPaletteVariable *CuiDialogsHost::findPaletteVariable(const NetworkId &, const std::string &)
{
    unimplemented("CuiDialogsHost::findPaletteVariable (TangibleObject::fetchCustomizationData, CustomizationData::findVariable)");
    return nullptr;
}

CuiPaletteVariable *CuiDialogsHost::findPaletteVariable(const Object &object, const std::string &fullName)
{
    return findPaletteVariable(object.getNetworkId(), fullName);
}

CuiPaletteVariable *CuiDialogsHost::findPaletteVariable(const NetworkId &object, const std::string &fullName, bool &found)
{
    CuiPaletteVariable *const variable = findPaletteVariable(object, fullName);
    found = variable != nullptr;
    return variable;
}

CuiPaletteVariable *CuiDialogsHost::findPaletteVariable(const Object &object, const std::string &fullName, bool &found)
{
    CuiPaletteVariable *const variable = findPaletteVariable(object, fullName);
    found = variable != nullptr;
    return variable;
}

int CuiDialogsHost::volumePageGetSelectedIndex(UIWidget &)
{
    unimplemented("CuiDialogsHost::volumePageGetSelectedIndex (UIVolumePage, no reconstructed widget)");
    return -1;
}

void CuiDialogsHost::volumePageSetSelectedIndex(UIWidget &, int) { unimplemented("CuiDialogsHost::volumePageSetSelectedIndex (UIVolumePage)"); }
void CuiDialogsHost::volumePageSetCellSize(UIWidget &, const UISize &) { unimplemented("CuiDialogsHost::volumePageSetCellSize (UIVolumePage)"); }
void CuiDialogsHost::volumePageSetCellPadding(UIWidget &, const UISize &) { unimplemented("CuiDialogsHost::volumePageSetCellPadding (UIVolumePage)"); }

void CuiDialogsHost::volumePageGetItems(UIWidget &, std::vector<UIWidget *> &out)
{
    out.clear();
    unimplemented("CuiDialogsHost::volumePageGetItems (UIVolumePage vtable +0x50)");
}

void CuiDialogsHost::volumePageUpdateLayout(UIWidget &) { unimplemented("CuiDialogsHost::volumePageUpdateLayout (UIVolumePage vtable +0x68)"); }

bool CuiDialogsHost::getProfileDirectoryName(std::string &out)
{
    out.clear();
    unimplemented("CuiDialogsHost::getProfileDirectoryName (player profile query)");
    return false;
}

void CuiDialogsHost::playSound(const std::string &) { unimplemented("CuiDialogsHost::playSound (SoundManager)"); }
void CuiDialogsHost::transitionNotify(const char *) { unimplemented("CuiDialogsHost::transitionNotify (SoundManager music fade)"); }

CuiDialogsHost::ConversationAnchorStatus CuiDialogsHost::getConversationAnchor(const NetworkId &, const void *, float &x1, float &y1, float &x2, float &y2)
{
    x1 = y1 = x2 = y2 = 0.0f;
    unimplemented("CuiDialogsHost::getConversationAnchor (CuiObjectTextManager, Camera::projectInCameraSpace)");
    return CAS_noObject;
}

bool CuiDialogsHost::canSeeTarget(const NetworkId &)
{
    unimplemented("CuiDialogsHost::canSeeTarget (CuiObjectTextManager::canSee)");
    return false;
}

int CuiDialogsHost::getFrameNumber()
{
    unimplemented("CuiDialogsHost::getFrameNumber");
    return 0;
}

float CuiDialogsHost::getFrameTime()
{
    unimplemented("CuiDialogsHost::getFrameTime (Clock::frameTime)");
    return 0.0f;
}
