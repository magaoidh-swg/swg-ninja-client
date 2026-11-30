// SuiEventTypes.h -- the SuiCommand subscribeToEvent event types (the value the server puts in a SCT_subscribeToEvent command).
#ifndef SWG_CLIENT_CUIGAME_SUI_SUIEVENTTYPES_H
#define SWG_CLIENT_CUIGAME_SUI_SUIEVENTTYPES_H

namespace SuiEventTypes
{
    enum Type
    {
        SET_none = 0,
        SET_onButton = 1,
        SET_onCheckbox = 2,
        SET_onEnabledChanged = 3,
        SET_onGenericSelection = 4,
        SET_onSliderbar = 5,
        SET_onTabbedPane = 6,
        SET_onTextbox = 7,
        SET_onVisibilityChanged = 8,
        SET_onClosedOk = 9,
        SET_onClosedCancel = 10,
        SET_numEventTypes = 11
    };
}

#endif
