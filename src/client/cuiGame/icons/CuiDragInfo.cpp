// CuiDragInfo.cpp -- see CuiDragInfo.h.
#include "CuiDragInfo.h"

#include "AttachmentData.h"
#include "ClientObject.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "UIBaseObject.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "WaypointData.h"

namespace
{
    // AttachmentData::AttachmentData(const Unicode::String &oob) -> set(oob): clear, unpack the first out of band entry of any type
    // (with OT_numTypes = 7) and let AttachmentData::set take it; the entry (not the payload) is deleted.
    AttachmentData *createAttachmentDataFromOob(const Unicode::String &oob)
    {
        AttachmentData *const ad = new AttachmentData;
        OutOfBandBase *const entry = OutOfBandPackager::unpackOne(oob, OutOfBandPackager::OT_numTypes);
        if (entry)
        {
            ad->set(*entry);
            delete entry;
        }
        return ad;
    }

    // AttachmentData::packToOob: only a waypoint attachment (type 1) is packed, at the given position
    void packAttachmentDataToOob(const AttachmentData &ad, Unicode::String &oob, int position)
    {
        if (ad.getType() == AttachmentData::T_waypoint && ad.getWaypointData())
            OutOfBandPackager::pack(*ad.getWaypointData(), position, oob);
    }
}

const UILowerString CuiDragInfo::Properties::CommandValue("DragCommandValue");
const UILowerString CuiDragInfo::Properties::CommandName("CmdName");
const UILowerString CuiDragInfo::Properties::CommandString("CmdStr");
const UILowerString CuiDragInfo::Properties::Oob("DragOob");
const UILowerString CuiDragInfo::Properties::DragInfoName("DragInfoName");

const char *const CuiDragInfo::DragTypes::GameObject = "GameObject";
const char *const CuiDragInfo::DragTypes::Command = "Command";
const char *const CuiDragInfo::DragTypes::AttachmentData = "AttachmentData";
const char *const CuiDragInfo::DragTypes::Macro = "Macro";

CuiDragInfo::CuiDragInfo()
: name(), str(), cmd(), objectId(), type(CuiDragInfoTypes::CDIT_none), commandValue(0.0f), commandValueValid(false), m_attachmentData(nullptr)
{
}

CuiDragInfo::CuiDragInfo(const UIBaseObject &dragWidget)
: name(), str(), cmd(), objectId(), type(CuiDragInfoTypes::CDIT_none), commandValue(0.0f), commandValueValid(false), m_attachmentData(nullptr)
{
    set(dragWidget);
}

CuiDragInfo::CuiDragInfo(const CuiDragInfo &rhs)
: name(rhs.name), str(rhs.str), cmd(rhs.cmd), objectId(rhs.objectId), type(rhs.type), commandValue(rhs.commandValue), commandValueValid(rhs.commandValueValid),
  m_attachmentData(rhs.m_attachmentData ? new AttachmentData(*rhs.m_attachmentData) : nullptr)
{
}

CuiDragInfo &CuiDragInfo::operator=(const CuiDragInfo &rhs)
{
    if (this != &rhs)
    {
        AttachmentData *const copy = rhs.m_attachmentData ? new AttachmentData(*rhs.m_attachmentData) : nullptr;
        name = rhs.name;
        str = rhs.str;
        cmd = rhs.cmd;
        objectId = rhs.objectId;
        type = rhs.type;
        commandValue = rhs.commandValue;
        commandValueValid = rhs.commandValueValid;
        delete m_attachmentData;
        m_attachmentData = copy;
    }
    return *this;
}

// clear, then the members
CuiDragInfo::~CuiDragInfo()
{
    clear();
}

void CuiDragInfo::clear()
{
    name.clear();
    str.clear();
    cmd.clear();
    objectId = NetworkId::cms_invalid;
    type = CuiDragInfoTypes::CDIT_none;
    commandValue = 0.0f;
    commandValueValid = false;
    delete m_attachmentData;   // AttachmentData::clear, then free
    m_attachmentData = nullptr;
}

void CuiDragInfo::setWidget(UIBaseObject &dragWidget) const
{
    if (commandValueValid)
        dragWidget.SetPropertyFloat(Properties::CommandValue, commandValue);
    else
        dragWidget.PurgeProperty(Properties::CommandValue);

    if (name.empty())
        dragWidget.RemoveProperty(Properties::DragInfoName);                   // virtual slot 9
    else
        dragWidget.SetProperty(Properties::DragInfoName, name);                // virtual slot 11

    dragWidget.RemoveProperty(UIWidget::PropertyName::Tooltip);

    switch (type)
    {
    case CuiDragInfoTypes::CDIT_command:
        if (str.empty())
            dragWidget.RemoveProperty(Properties::CommandString);
        else
            dragWidget.SetPropertyNarrow(Properties::CommandString, str);
        if (cmd.empty())
            dragWidget.RemoveProperty(Properties::CommandName);
        else
            dragWidget.SetPropertyNarrow(Properties::CommandName, cmd);
        dragWidget.SetPropertyNarrow(UIWidget::PropertyName::DragType, DragTypes::Command);
        break;

    case CuiDragInfoTypes::CDIT_macro:
        if (str.empty())
            dragWidget.RemoveProperty(Properties::CommandString);
        else
            dragWidget.SetPropertyNarrow(Properties::CommandString, str);
        if (cmd.empty())
            dragWidget.RemoveProperty(Properties::CommandName);
        else
            dragWidget.SetPropertyNarrow(Properties::CommandName, cmd);
        dragWidget.SetPropertyNarrow(UIWidget::PropertyName::DragType, DragTypes::Macro);
        break;

    case CuiDragInfoTypes::CDIT_object:
        dragWidget.SetPropertyNarrow(UIWidget::PropertyName::DragType, DragTypes::GameObject);
        dragWidget.RemoveProperty(Properties::CommandName);
        dragWidget.RemoveProperty(Properties::CommandString);
        break;

    case CuiDragInfoTypes::CDIT_attachmentData:
        dragWidget.SetPropertyNarrow(UIWidget::PropertyName::DragType, DragTypes::AttachmentData);
        if (m_attachmentData)
        {
            Unicode::String oob;
            packAttachmentDataToOob(*m_attachmentData, oob, -3);
            dragWidget.SetProperty(Properties::Oob, oob);
        }
        else
            dragWidget.RemoveProperty(Properties::Oob);
        break;

    default:
        break;
    }

    dragWidget.SetPropertyBoolean(UIWidget::PropertyName::Dragable, true);
}

void CuiDragInfo::set(const UIBaseObject &dragWidget)
{
    clear();

    if (!dragWidget.GetProperty(Properties::DragInfoName, name))
        name.clear();

    UIString dragType;
    if (!dragWidget.GetProperty(UIWidget::PropertyName::DragType, dragType))
        return;

    // objects are dropped through the widgets that show them
    if (caseInsensitiveCompare(dragType, UIUnicode::narrowToWide(DragTypes::GameObject)))
    {
        const CuiDragObjectSource *const source = dynamic_cast<const CuiDragObjectSource *>(&dragWidget);
        if (source)
        {
            const Object *const dropped = source->getDragSourceObject();
            if (dropped)
            {
                objectId = CachedNetworkId(dropped->getNetworkId());   // operator
                type = CuiDragInfoTypes::CDIT_object;
            }
        }
        return;
    }

    // ui and skill commands are dropped through the command properties
    static const UIString s_uiCommand = UIUnicode::narrowToWide("UICommand");
    static const UIString s_skillCommand = UIUnicode::narrowToWide("SkillCommand");
    if (caseInsensitiveCompare(dragType, UIUnicode::narrowToWide(DragTypes::Command)) || caseInsensitiveCompare(dragType, s_uiCommand) ||
        caseInsensitiveCompare(dragType, s_skillCommand))
    {
        if (!dragWidget.GetPropertyNarrow(Properties::CommandName, cmd))
            cmd.clear();
        if (!dragWidget.GetPropertyNarrow(Properties::CommandString, str))
            str.clear();
        commandValueValid = dragWidget.GetPropertyFloat(Properties::CommandValue, commandValue);
        type = CuiDragInfoTypes::CDIT_command;
        return;
    }

    if (caseInsensitiveCompare(dragType, UIUnicode::narrowToWide(DragTypes::Macro)))
    {
        if (!dragWidget.GetPropertyNarrow(Properties::CommandName, cmd))
            cmd.clear();
        if (!dragWidget.GetPropertyNarrow(Properties::CommandString, str))
            str.clear();
        commandValueValid = false;
        type = getDragType(UIUnicode::wideToNarrow(dragType));   // the exact (case sensitive) name: a drag type spelled "macro" gives CDIT_none
        return;
    }

    if (caseInsensitiveCompare(dragType, UIUnicode::narrowToWide(DragTypes::AttachmentData)))
    {
        Unicode::String oob;
        dragWidget.GetProperty(Properties::Oob, oob);
        type = CuiDragInfoTypes::CDIT_attachmentData;
        commandValueValid = false;
        commandValue = 0.0f;
        cmd.clear();
        m_attachmentData = createAttachmentDataFromOob(oob);   // new AttachmentData(oob)
    }
}

void CuiDragInfo::set(const AttachmentData &ad)
{
    clear();
    type = CuiDragInfoTypes::CDIT_attachmentData;
    commandValueValid = false;
    commandValue = 0.0f;
    cmd.clear();
    m_attachmentData = new AttachmentData(ad);
}

ClientObject *CuiDragInfo::getClientObject() const
{
    if (type != CuiDragInfoTypes::CDIT_object)
        return nullptr;
    return dynamic_cast<ClientObject *>(objectId.getObject());
}

const char *CuiDragInfo::getDragTypeString(int type)
{
    switch (type)
    {
    case CuiDragInfoTypes::CDIT_object: return DragTypes::GameObject;
    case CuiDragInfoTypes::CDIT_command: return DragTypes::Command;
    case CuiDragInfoTypes::CDIT_attachmentData: return DragTypes::AttachmentData;
    case CuiDragInfoTypes::CDIT_macro: return DragTypes::Macro;
    default: return nullptr;
    }
}

// GameObject, Command, Macro, AttachmentData are tried in that order, each an exact comparison
CuiDragInfoTypes::Type CuiDragInfo::getDragType(const std::string &s)
{
    if (s == DragTypes::GameObject)
        return CuiDragInfoTypes::CDIT_object;
    if (s == DragTypes::Command)
        return CuiDragInfoTypes::CDIT_command;
    if (s == DragTypes::Macro)
        return CuiDragInfoTypes::CDIT_macro;
    if (s == DragTypes::AttachmentData)
        return CuiDragInfoTypes::CDIT_attachmentData;
    return CuiDragInfoTypes::CDIT_none;
}

bool CuiDragInfo::caseInsensitiveCompare(const UIString &a, const UIString &b)
{
    if (a.size() != b.size())
        return false;
    if (a.empty())
        return false;   // the original returns false when both strings are empty
    return UIUnicode::icmp(a, b) == 0;
}

// std::map<CuiDragInfo, ...> ordering (see the header)
bool CuiDragInfo::operator<(const CuiDragInfo &rhs) const
{
    if (type < rhs.type)
        return true;
    if (type != rhs.type)
        return false;

    if (objectId.getNetworkId() < rhs.objectId.getNetworkId())
        return true;
    if (!(objectId.getNetworkId() == rhs.objectId.getNetworkId()))
        return false;

    if (cmd < rhs.cmd)
        return true;
    if (cmd != rhs.cmd)
        return false;

    if (str < rhs.str)
        return true;
    if (str != rhs.str)
        return false;

    if (name < rhs.name)
        return true;
    if (name != rhs.name)
        return false;

    return commandValueValid && commandValue < rhs.commandValue;
}
