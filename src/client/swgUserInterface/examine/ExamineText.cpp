// ExamineText.cpp -- see ExamineText.h.
#include "ExamineText.h"

#include "ClientObject.h"
#include "ExamineHost.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"

namespace
{
    Unicode::String narrow(const char *s)
    {
        Unicode::String result;
        for (; *s; ++s)
            result.push_back(static_cast<Unicode::unicode_char_t>(static_cast<unsigned char>(*s)));
        return result;
    }

    StringId ui(const char *text)
    {
        return StringId(std::string("ui"), std::string(text));
    }
}

void ExamineText::formatObjectHeaderAndDesc(const ClientObject &object, Unicode::String &header, Unicode::String &desc)
{
    header.append(object.getLocalizedName());
    header.push_back(static_cast<Unicode::unicode_char_t>(10));
    header.append(ExamineHost::host().getGameObjectTypeName(object));
    if (!object.getLocalizedDescription(desc) && !desc.empty())
        desc.clear();
}

bool ExamineText::formatHeaderAndDesc(const NetworkId &id, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal, int &frame)
{
    Object *const object = NetworkIdManager::getObjectById(id);
    header.clear();
    attribs.clear();
    if (!ObjectAttributeManager::formatAttributesIfNewer(id, attribs, minimal, frame))
        return false;

    if (object)
    {
        // the original hands the Object straight to ClientObject::getLocalizedName: every networked object of the client is a ClientObject
        ClientObject *const clientObject = object->asClientObject();
        if (clientObject)
        {
            formatObjectHeaderAndDesc(*clientObject, header, desc);
            return true;
        }
    }
    if (ExamineHost::host().formatUnloadedObject(id, header))
    {
        desc.clear();
        return true;
    }
    return false;
}

bool ExamineText::formatDescription(const NetworkId &id, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal)
{
    int frame = 0;
    return formatHeaderAndDesc(id, header, desc, attribs, minimal, frame);
}

StringId ExamineText::Ids::fetchingGuild() { return ui("examine_fetchingguild"); }
StringId ExamineText::Ids::fetchingBadges() { return ui("examine_fetchingbadges"); }
StringId ExamineText::Ids::fetchingBio() { return ui("examine_fetchingbio"); }
StringId ExamineText::Ids::fetchingTitle() { return ui("examine_fetchingtitle"); }
StringId ExamineText::Ids::noTitle() { return ui("examine_notitle"); }
StringId ExamineText::Ids::titleLabel() { return ui("examine_title"); }
StringId ExamineText::Ids::guildLabel() { return ui("examine_guild"); }
StringId ExamineText::Ids::badgesLabel() { return ui("examine_badges"); }
StringId ExamineText::Ids::unguilded() { return ui("examine_unguilded"); }
StringId ExamineText::Ids::noBadges() { return ui("examine_nobadges"); }
StringId ExamineText::Ids::viewerTooltip() { return ui("tooltip_viewer_3d_controls"); }

const Unicode::String &ExamineText::labelColor()
{
    static const Unicode::String s_value = narrow("\\#pcontrast1 ");
    return s_value;
}

const Unicode::String &ExamineText::labelSeparator()
{
    static const Unicode::String s_value = narrow("  \\>024\\#.");
    return s_value;
}

const Unicode::String &ExamineText::lineEnd()
{
    static const Unicode::String s_value = narrow("\\>000\n");
    return s_value;
}
