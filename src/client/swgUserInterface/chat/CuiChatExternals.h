// CuiChatExternals.h -- string ids of the chat library and the UNIMPLEMENTED log.
//
// The StringId statics are the compiler-generated initialisers of the original (each builds a StringId("ui", text) at a global):
//   token_in (init, "ui" / "token_in")  spatial_station_pilot (init)  spatial_station_operations
//   spatial_station_gunner.  The rest are the ids the chat window and the spatial chat manager use (tables "ui" / "ui_cmnty").
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATEXTERNALS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATEXTERNALS_H

#include "StringId.h"

namespace CuiStringIdsChat
{
    const StringId &token_in();
    const StringId &spatial_station_pilot();
    const StringId &spatial_station_operations();
    const StringId &spatial_station_gunner();
    const StringId &msg_truncated_spatial();          // sendFakeSystemMessage of the over-long line
    const StringId &channel_unavailable();            // CuiStringIdsChatRoom, table "ui_chatroom"
    const StringId &lekku_no_comprehend();            // table "game_language"
}

namespace CuiChatExternals
{
    // logs "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    // test support
    void resetUnimplementedLog();
    unsigned int getUnimplementedCount();
}

#endif
