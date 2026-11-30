// CuiPersistentMessageManager.h -- the player's mail: the header / body store, requests for bodies and deletions, sending, the "new mail" flag and the notifications the
// mail windows listen to.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUIPERSISTENTMESSAGEMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUIPERSISTENTMESSAGEMANAGER_H

#include "GameMessageTypes.h"
#include "Unicode.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

class AttachmentData;
class ClientObject;
class WaypointDataBase;
namespace MessageDispatch { class Receiver; }

class CuiPersistentMessageManager
{
public:
    typedef PersistentMailData Data;                          // ChatPersistentMessageToClientData
    typedef std::vector<Data> DataVector;
    typedef std::vector<std::string> StringVector;
    typedef std::vector<AttachmentData *> Attachments;

    struct Messages
    {
        struct HeaderReceived { typedef Data Payload; };
        struct BodyReceived { typedef Data Payload; };
        struct MessageFailed { typedef Unicode::String Payload; };
        struct AttachObject { typedef ClientObject Payload; };
        struct StartComposing { typedef Data Payload; };                  // the recipients are in the sender name member
        struct EmailListChanged { typedef bool Payload; };
    };

    static const float cs_expireTimeLimit;                                // MessageInfo::EXPIRE_TIME_LIMIT = 60000 ms
    static const float cs_bodyRequestInterval;                            // 5.0 s
    static const float cs_deleteInterval;                                 // 0.1 s
    static const float cs_newMailSoundInterval;                           // 5.0 s

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver *getReceiver();                      // the Listener, for tests
    static void clear();
    static void update(float deltaTime);

    static const Data *getData(uint32_t id);
    static const Attachments *getAttachments(uint32_t id);
    static void getDataVector(DataVector &dv);

    static void sendMessage(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand);
    static void sendMessageToMultiple(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand);
    static void sendMessage(const StringVector &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand);

    static void receiveMessage(const Data &data);
    static void deleteMessage(uint32_t id);
    static void emptyMail(bool confirmed);
    static void onEmptyMailBoxClosed(bool affirmative);
    static void requestMessageBody(uint32_t id);
    static bool validateRecepientsString(const std::string &targetName);
    static bool parseRecepientsString(const std::string &recepients, StringVector &sv);
    static bool hasNewMail();
    static void setHasNewMail(bool b);
    static void checkNewMailStatus(bool status);
    static void processData(Data &data);
    static bool checkDatapadSaveOk(const WaypointDataBase &wd);
    static int getCompositionWindowCount();
    static void setCompositionWindowCount(int count);
    static void attachObjectToComposeWindow(ClientObject &obj);
    static void startComposingNewMessage(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob);
    static void startWritingEmailsToDisk();
    // "the mail export waits for the bodies of the headers".  The export itself (in the production host: ManagersServices.cpp) clears it first
    // thing, so a header that arrives after the export is not requested any more.
    static void setWaitingForBodiesToWriteEmailsToDisk(bool waiting);

    // test support
    static void setDebugOutput(bool enable);                              // DebugFlags "ClientUserInterface" / "pmDebugOutput"
    static void resetForTest();
    static size_t getMessageInfoCountForTest();
    static size_t getPendingBodyRequestCountForTest();
    static size_t getPendingDeleteCountForTest();
    static bool isWaitingForBodiesForTest();
};

#endif
