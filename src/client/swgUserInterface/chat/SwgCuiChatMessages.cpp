// SwgCuiChatMessages.cpp -- see SwgCuiChatMessages.h.
#include "SwgCuiChatMessages.h"

#include "UnicodeUtils.h"

namespace
{
    // the process wide transceivers (static objects of the original)
    template <class T> T &once() { static T *const t = new T; return *t; }
}

void SwgCuiChatMessages::emitChatStartInput(const Unicode::String &text) { once<ChatStartInputTransceiver>().emitMessage(text); }

void SwgCuiChatMessages::emitDebugPrintUi(const Unicode::String &text) { once<DebugPrintUiTransceiver>().emitMessage(text); }

// the narrow text is widened, then emitted like the wide text
void SwgCuiChatMessages::emitDebugPrintUi(const char *narrowText)
{
    emitDebugPrintUi(Unicode::narrowToWide(narrowText ? narrowText : ""));
}

void SwgCuiChatMessages::emitWhoStatusMessage(const Unicode::String &text) { once<WhoStatusMessageTransceiver>().emitMessage(text); }
