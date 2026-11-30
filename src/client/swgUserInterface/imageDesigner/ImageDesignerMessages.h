// ImageDesignerMessages.h -- PlayerCreatureController::Messages::ImageDesignerChangeReceived / ImageDesignerCancelReceived: the two message tags the image designer windows listen
// to (RTTI names in the OwnedTransceiver types of both windows), their process wide transceivers, and the code that feeds them from the controller messages 0x238 / 0x239.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_IMAGEDESIGNERMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_IMAGEDESIGNERMESSAGES_H

#include "SharedImageDesignerManager.h"
#include "Transceiver.h"

#include <memory>

class ControllerMessageData;

namespace WorldControllerPayload { class ImageDesignChangeData; }

namespace ImageDesignerMessages
{
    struct ImageDesignerChangeReceived
    {
        typedef SharedImageDesignerManagerSession Payload;
    };
    struct ImageDesignerCancelReceived
    {
        typedef SharedImageDesignerManagerSession Payload;
    };
    typedef MessageDispatch::Transceiver<SharedImageDesignerManagerSession const &, ImageDesignerChangeReceived> ChangeReceivedTransceiver;
    typedef MessageDispatch::Transceiver<SharedImageDesignerManagerSession const &, ImageDesignerCancelReceived> CancelReceivedTransceiver;

    ChangeReceivedTransceiver &changeReceived();
    CancelReceivedTransceiver &cancelReceived();

    // PlayerCreatureController::handleMessage case 0x238 / 0x239: Session(message), then the emit
    void handleImageDesignChangeMessage(ImageDesignChangeFields const &message);
    void handleImageDesignRejectMessage(ImageDesignChangeFields const &message);

    // the wire payload (WorldControllerPayload::ImageDesignChangeData, ids 0x238 / 0x239) of the fields a window sends, and back
    std::shared_ptr<ControllerMessageData> makeWireData(ImageDesignChangeFields const &fields, int messageId);
    ImageDesignChangeFields fieldsFromWire(WorldControllerPayload::ImageDesignChangeData const &data);
}

#endif
