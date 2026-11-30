// CuiStringIdsAlarm.cpp -- see CuiStringIdsAlarm.h.
#include "CuiStringIdsAlarm.h"

#define SWG_UI_ALARM_STRING_ID(name)                                                                                         \
    const StringId &CuiStringIdsAlarm::name()                                                                                \
    {                                                                                                                        \
        static const StringId id("ui_alarm", #name);                                                                         \
        return id;                                                                                                           \
    }

SWG_UI_ALARM_STRING_ID(alarm_add_at_invalid_hour)
SWG_UI_ALARM_STRING_ID(alarm_add_at_invalid_minute)
SWG_UI_ALARM_STRING_ID(alarm_am)
SWG_UI_ALARM_STRING_ID(alarm_at_invalid)
SWG_UI_ALARM_STRING_ID(alarm_expired)
SWG_UI_ALARM_STRING_ID(alarm_id_expires)
SWG_UI_ALARM_STRING_ID(alarm_id_invalid)
SWG_UI_ALARM_STRING_ID(alarm_in_invalid)
SWG_UI_ALARM_STRING_ID(alarm_maximum_reached)
SWG_UI_ALARM_STRING_ID(alarm_midnight)
SWG_UI_ALARM_STRING_ID(alarm_none)
SWG_UI_ALARM_STRING_ID(alarm_noon)
SWG_UI_ALARM_STRING_ID(alarm_number)
SWG_UI_ALARM_STRING_ID(alarm_pm)
SWG_UI_ALARM_STRING_ID(alarm_recurring)
SWG_UI_ALARM_STRING_ID(alarm_remaining)
SWG_UI_ALARM_STRING_ID(alarm_remove)
SWG_UI_ALARM_STRING_ID(alarm_title)

#undef SWG_UI_ALARM_STRING_ID
