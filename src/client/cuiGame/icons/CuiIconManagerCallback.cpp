// CuiIconManagerCallback.cpp -- see CuiIconManagerCallback.h.
#include "CuiIconManagerCallback.h"

void CuiIconManagerCallback::overrideCursor(const ClientObject &, UICursor *&) const {}

bool CuiIconManagerCallback::overrideDoubleClick(const UIWidget &) const { return false; }
