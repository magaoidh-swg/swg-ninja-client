// ExamineText.h -- the examine text of an object id: ObjectAttributeManager::formatDescription / formatHeaderAndDesc / formatObjectHeaderAndDesc and the localized
// string ids of the examine screens.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINETEXT_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINETEXT_H

#include "StringId.h"
#include "Unicode.h"

class ClientObject;
class NetworkId;

namespace ExamineText
{
    // `header` is appended to (the caller clears it), `desc` is replaced (cleared when the object has no description).
    void formatObjectHeaderAndDesc(const ClientObject &object, Unicode::String &header, Unicode::String &desc);

    // false (the three strings undefined but header / attribs cleared) when the attribute list of the id is not newer than `frame`.
    bool formatHeaderAndDesc(const NetworkId &id, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal, int &frame);

    bool formatDescription(const NetworkId &id, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal);

    // The "ui" string table ids of the examine screens (the static StringId objects of the SwgCuiInventoryInfo translation unit).
    namespace Ids
    {
        StringId fetchingGuild();         // examine_fetchingguild
        StringId fetchingBadges();        // examine_fetchingbadges
        StringId fetchingBio();           // examine_fetchingbio
        StringId fetchingTitle();         // examine_fetchingtitle
        StringId noTitle();               // examine_notitle
        StringId titleLabel();            // examine_title
        StringId guildLabel();            // examine_guild
        StringId badgesLabel();           // examine_badges
        StringId unguilded();             // examine_unguilded
        StringId noBadges();              // examine_nobadges
        StringId viewerTooltip();         // tooltip_viewer_3d_controls
    }

    // The control strings of the player examine text (statics of the same translation unit): the label colour "\#pcontrast1 " (string), the
    // label / value separator "  \>024\#." and the line end "\>000\n".
    const Unicode::String &labelColor();
    const Unicode::String &labelSeparator();
    const Unicode::String &lineEnd();
}

#endif
