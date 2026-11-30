// CuiContainerSelectionChanged.h -- the "selection of a container widget changed" message: payload (index of the last selected object, that object), identifier type
// CuiContainerSelectionChanged::Type.  Header only, like the original.
//
#ifndef SWG_CLIENT_USERINTERFACE_CUICONTAINERSELECTIONCHANGED_H
#define SWG_CLIENT_USERINTERFACE_CUICONTAINERSELECTIONCHANGED_H

#include "Transceiver.h"

#include <utility>

class ClientObject;

struct CuiContainerSelectionChanged
{
    typedef std::pair<int, ClientObject *> Payload;
    struct Type
    {
    };
    typedef MessageDispatch::Transceiver<const Payload &, Type> TransceiverType;
};

#endif
