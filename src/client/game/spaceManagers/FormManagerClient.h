// FormManagerClient.h -- the client half of the form based object editing: packs the form data and sends it to the server as the "sendFormObjectData" command, and
// announces the form data the server sends back for an object that is being edited.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_FORMMANAGERCLIENT_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_FORMMANAGERCLIENT_H

#include "FormManager.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <utility>

class Vector;

class FormManagerClient : public FormManager
{
public:
    struct Messages
    {
        struct EditFormData { typedef std::pair<NetworkId, Unicode::String> Payload; };
    };

    static void install();
    static void remove();
    static bool isClientInstalled();

    static void sendCreateObjectData(const std::string &templateName, const Vector &position, const NetworkId &cell, const FormManager::UnpackedFormData &dataMap);
    static void sendEditObjectData(const NetworkId &objectToEdit, const FormManager::UnpackedFormData &dataMap);
    static void requestEditObject(const NetworkId &objectToEdit);
    static void handleReceiveEditObjectData(const NetworkId &objectToEdit, const FormManager::UnpackedFormData &dataMap);
};

#endif
