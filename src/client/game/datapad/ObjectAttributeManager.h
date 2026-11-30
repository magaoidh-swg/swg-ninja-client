// ObjectAttributeManager.h -- the client cache of the "examine" attribute lists the server sends per object (AttributeListMessage), the batched refresh
// requests and the formatting of an attribute list into the coloured text of the examine window.
//
#ifndef SWG_CLIENT_GAME_DATAPAD_OBJECTATTRIBUTEMANAGER_H
#define SWG_CLIENT_GAME_DATAPAD_OBJECTATTRIBUTEMANAGER_H

#include "NetworkId.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class AttributeListMessage;
class ClientObject;
class Object;

class ObjectAttributeManager
{
public:
    typedef std::pair<std::string, Unicode::String> AttributePair;
    typedef std::vector<AttributePair> AttributeVector;

    struct Messages
    {
        struct AttributesChanged
        {
            typedef NetworkId Payload;
        };
    };
    typedef MessageDispatch::Transceiver<const Messages::AttributesChanged::Payload &, Messages::AttributesChanged> AttributesChangedTransceiver;

    static void install();
    static void remove();
    static bool isInstalled();
    static void reset();
    static void update(float elapsedTime);

    static void updateAttributes(const NetworkId &id, const AttributeVector &av);
    static void requestUpdate(const NetworkId &id, bool updateIfAttributesAreEmpty = false);
    static bool hasAttributesForId(const NetworkId &id);
    static bool getAttributes(const NetworkId &id, AttributeVector &av, bool forceUpdate = true, bool updateIfAttributesAreEmpty = false);
    static bool getAttributesIfNewer(const NetworkId &id, AttributeVector &av, int &frame, bool forceUpdate, bool updateIfAttributesAreEmpty);
    static void setObjectAttributesDirty(const NetworkId &id);
    static AttributePair *findAttribute(AttributeVector &av, const std::string &name);

    // the client side attributes merged into the server list and the debug text of an object
    static void populateMergedAttributes(const ClientObject &obj, AttributeVector &mergedAttributeVector, const AttributeVector &av);
    static void formatDebugInfo(const Object &object, Unicode::String &str);

    static void formatAttributes(const AttributeVector &av, Unicode::String &str, bool minimal);
    static bool formatAttributes(const NetworkId &id, Unicode::String &str, bool minimal);
    static bool formatAttributesIfNewer(const NetworkId &id, Unicode::String &str, bool minimal, int &frame);

    // the AttributeListMessage arrives as a GameNetworkMessage in this build: the Listener body for it
    static void handleAttributeListMessage(const AttributeListMessage &message);

    static AttributesChangedTransceiver &getAttributesChangedTransceiver();
    static const std::string ms_nameStringTable;                                                             // "obj_attr_n"

    // test access
    static size_t getCachedCount();
    static size_t getPendingRequestCount();
    static const std::vector<std::string> &getMinimalAttributeNames();
    static int getCachedFrame(const NetworkId &id);
};

#endif
