// CuiDragInfo.h -- what a dragged widget carries: a game object, a command (name and / or command string, optional value), a macro, or an attachment.
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIDRAGINFO_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIDRAGINFO_H

#include "CachedNetworkId.h"
#include "CuiDragInfoTypes.h"
#include "UILowerString.h"
#include "UIString.h"

#include <string>

class AttachmentData;
class ClientObject;
class Object;
class UIBaseObject;

// implemented by the widgets that show a game object (CuiWidget3dObjectViewer, CuiWidget3dObjectListViewer): the object a drop of that widget moves
class CuiDragObjectSource
{
public:
    virtual ~CuiDragObjectSource() {}
    virtual Object *getDragSourceObject() const = 0;   // CuiWidget3dObjectViewer::getObject / CuiWidget3dObjectListViewer::getLastObject
};

class CuiDragInfo
{
public:
    struct Properties
    {
        static const UILowerString CommandValue;    // "DragCommandValue"
        static const UILowerString CommandName;     // "CmdName"
        static const UILowerString CommandString;   // "CmdStr"
        static const UILowerString Oob;             // "DragOob"
        static const UILowerString DragInfoName;    // "DragInfoName"
    };

    struct DragTypes
    {
        static const char *const GameObject;
        static const char *const Command;
        static const char *const AttachmentData;
        static const char *const Macro;
    };

    CuiDragInfo();
    explicit CuiDragInfo(const UIBaseObject &dragWidget);
    CuiDragInfo(const CuiDragInfo &rhs);
    CuiDragInfo &operator=(const CuiDragInfo &rhs);
    ~CuiDragInfo();

    void set(const UIBaseObject &dragWidget);
    void set(const AttachmentData &ad);
    void setWidget(UIBaseObject &dragWidget) const;
    void clear();
    ClientObject *getClientObject() const;
    bool ok() const { return type != CuiDragInfoTypes::CDIT_none; }
    bool operator<(const CuiDragInfo &rhs) const;
    const AttachmentData *getAttachmentData() const { return m_attachmentData; }

    static const char *getDragTypeString(int type);
    static CuiDragInfoTypes::Type getDragType(const std::string &str);
    // the lengths must be equal and non zero, then every character compares equal ignoring ASCII case
    static bool caseInsensitiveCompare(const UIString &a, const UIString &b);

    UIString name;
    std::string str;
    std::string cmd;
    CachedNetworkId objectId;
    CuiDragInfoTypes::Type type;
    float commandValue;
    bool commandValueValid;

private:
    AttachmentData *m_attachmentData;
};

#endif
