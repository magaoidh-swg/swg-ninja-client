// FormManagerClient.cpp -- see FormManagerClient.h.
#include "FormManagerClient.h"

#include "ClientCommandQueue.h"
#include "ExitChain.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <cstdio>

namespace
{
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const FormManagerClient::Messages::EditFormData::Payload &, FormManagerClient::Messages::EditFormData> s_editFormData;
    }

    const Unicode::String &space()   // built by from the " " literal
    {
        static const Unicode::String s_space(Unicode::narrowToWide(" "));
        return s_space;
    }

    bool s_installed = false;
}

void FormManagerClient::install()
{
    FormManager::install();
    if (!s_installed)
    {
        s_installed = true;
        ExitChain::add(&FormManagerClient::remove, "FormManagerClient::remove");
    }
}

void FormManagerClient::remove()
{
    if (s_installed)
        s_installed = false;
}

bool FormManagerClient::isClientInstalled() { return s_installed; }

void FormManagerClient::sendCreateObjectData(const std::string &templateName, const Vector &position, const NetworkId &cell, const FormManager::UnpackedFormData &dataMap)
{
    if (!s_installed)
        return;

    // "<CREATE_OBJECT> <template> <x> <y> <z> <cell> <datamap>"
    char buf[0x400];
    std::snprintf(buf, sizeof(buf), "%d %s %f %f %f %s", static_cast<int>(FormManager::CREATE_OBJECT), templateName.c_str(), static_cast<double>(position.x),
                  static_cast<double>(position.y), static_cast<double>(position.z), cell.getValueString().c_str());
    Unicode::String params(Unicode::narrowToWide(buf));
    const FormManager::PackedFormData packedData = FormManager::packFormData(dataMap);
    params += space() + packedData;

    ClientCommandQueue::enqueueCommand(FormManager::getFormCommandName(), NetworkId::cms_invalid, params);
}

void FormManagerClient::sendEditObjectData(const NetworkId &objectToEdit, const FormManager::UnpackedFormData &dataMap)
{
    if (!s_installed)
        return;

    // "<EDIT_OBJECT> <datamap>"
    char buf[0x400];
    std::snprintf(buf, sizeof(buf), "%d ", static_cast<int>(FormManager::EDIT_OBJECT));
    Unicode::String params(Unicode::narrowToWide(buf));
    const FormManager::PackedFormData packedData = FormManager::packFormData(dataMap);
    params += space() + packedData;

    ClientCommandQueue::enqueueCommand(FormManager::getFormCommandName(), objectToEdit, params);
}

void FormManagerClient::requestEditObject(const NetworkId &objectToEdit)
{
    if (!s_installed)
        return;

    // "<REQUEST_EDIT_OBJECT>"
    char buf[0x400];
    std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(FormManager::REQUEST_EDIT_OBJECT));
    const Unicode::String params(Unicode::narrowToWide(buf));

    ClientCommandQueue::enqueueCommand(FormManager::getFormCommandName(), objectToEdit, params);
}

void FormManagerClient::handleReceiveEditObjectData(const NetworkId &objectToEdit, const FormManager::UnpackedFormData &dataMap)
{
    if (!s_installed)
        return;

    const FormManager::PackedFormData packedData = FormManager::packFormData(dataMap);
    Transceivers::s_editFormData.emitMessage(Messages::EditFormData::Payload(objectToEdit, packedData));
}
