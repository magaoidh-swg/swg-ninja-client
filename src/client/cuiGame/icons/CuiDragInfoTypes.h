// CuiDragInfoTypes.h -- the payload kinds of a drag and drop (CuiDragInfo::type).
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIDRAGINFOTYPES_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIDRAGINFOTYPES_H

namespace CuiDragInfoTypes
{
    enum Type
    {
        CDIT_none = 0,
        CDIT_object = 1,
        CDIT_command = 2,
        CDIT_attachmentData = 3,
        CDIT_macro = 4
    };
}

#endif
