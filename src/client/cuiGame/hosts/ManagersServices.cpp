// ManagersServices.cpp -- the production bindings of CuiManagersHost::Services.  The executable's CuiManagersHost (ClientGameHosts.cpp)
// leaves six neighbours of the mail and destroy flows on the logging defaults; these functions answer them from the game:
//   showEmptyMailConfirmation / closeEmptyMailConfirmation  CuiPersistentMessageManager::emptyMail: the yes / no box (CuiMessageBox) whose close callback empties the mail
//   checkPlayerDatapadForWaypoint: the datapad walk with ClientWaypointObject::matchesWaypointData ("save the attached waypoint" asks it)
//   getPlayerGroupMemberNames  the "group" recipient (GroupManager::getGroupMembers, ClientObject::getObjectName)
//   performAction  CuiActionManager::performAction (the friends window's mail button; the server's UI action message)
//   askConfirmDelete / showConfirmDelete  CuiInventoryManager::destroyObject (CuiPreferences "confirmObjDelete", the yes / no box, answered
//                                                            through CuiInventoryManager::onConfirmDeleteAnswered): deleting a waypoint, an item or a mission from a window
// Before this the mail "empty" button did nothing, a saved attachment waypoint was refused as if the player had no datapad, "group" as a recipient sent to nobody and every
// destroy went out without the confirmation the default preference asks for.
#include "ScreenHostsInternal.h"

#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMessageBox.h"
#include "CuiPersistentMessageManager.h"
#include "CuiPreferences.h"
#include "Game.h"
#include "Os.h"
#include "StringId.h"
#include "UnicodeUtils.h"
#include "WaypointData.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace
{
    bool s_installed = false;
    CuiMessageBox *s_emptyMailBox = nullptr;

    UIString toUi(const Unicode::String &text) { return UIString(text.begin(), text.end()); }

    // the box that was asked closed; the answer is yes (4) or ok (1) -> the mail goes
    void emptyMailBoxClosed(const CuiMessageBox &box)
    {
        if (&box != s_emptyMailBox)
            return;
        s_emptyMailBox = nullptr;
        CuiPersistentMessageManager::onEmptyMailBoxClosed(box.completedAffirmative());
    }

    void showEmptyMailConfirmation(const Unicode::String &text)
    {
        s_emptyMailBox = CuiMessageBox::createYesNoBox(toUi(text), &emptyMailBoxClosed, true);        // the yes / no box with the closed callback
    }

    void closeEmptyMailConfirmation()
    {
        if (s_emptyMailBox)
            s_emptyMailBox->closeMessageBox();                                                            // its close callback forgets the box
    }

    // the box's closed callback; yes (4) or ok (1) destroys the object remembered last.  The original keeps no pointer to the box and does not close an
    // earlier one: every box that is still open answers for the last remembered object.
    void confirmDeleteBoxClosed(const CuiMessageBox &box)
    {
        CuiInventoryManager::onConfirmDeleteAnswered(box.completedAffirmative());
    }

    void showConfirmDelete(const Unicode::String &text)
    {
        CuiMessageBox::createYesNoBox(toUi(text), &confirmDeleteBoxClosed, true);
    }

    bool askConfirmDelete() { return CuiPreferences::getConfirmObjDelete(); }

    // the named UI action (the friends window's "send mail" -> persistentMessageComposer, the server's UI action controller message)
    void performAction(const std::string &actionId, const Unicode::String &params) { CuiActionManager::performAction(actionId, params); }

    // 0 no player creature / no datapad / the datapad has no container; 1 the datapad holds a waypoint object that stands for the data; 2 none does
    int checkPlayerDatapadForWaypoint(const WaypointDataBase &data)
    {
        CreatureObject *const player = Game::getPlayerCreature();
        if (!player)
            return 0;
        ClientObject *const datapad = player->getDatapad();
        if (!datapad)
            return 0;
        const Container *const container = ContainerInterface::getContainer(*static_cast<const Object *>(datapad));
        if (!container)
            return 0;
        for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
        {
            const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>((*i).getObject());
            if (waypoint && waypoint->matchesWaypointData(data))
                return 1;
        }
        return 2;
    }

    // the "group" recipient: the first word of the name of every player character of the player's group (GroupManager::getGroupMembers, and the object name
    // split at white space).  The result of the split is not tested: a member whose name is not known yet adds an empty recipient, as in the original.
    void getPlayerGroupMemberNames(std::vector<std::string> &names)
    {
        const CreatureObject *const player = Game::getPlayerCreature();
        if (!player)
            return;
        std::set<CreatureObject *> members;
        CreatureObject::getGroupMembers(*player, members);
        for (std::set<CreatureObject *>::const_iterator i = members.begin(); i != members.end(); ++i)
        {
            const CreatureObject *const member = *i;
            if (!member->isPlayerOrAttackerFlagged())
                continue;
            const std::string name = Unicode::wideToNarrow(member->getObjectName());
            std::string token;
            size_t end = 0;
            Unicode::getFirstToken(name, 0, end, token);                                                   // the answer is ignored
            names.push_back(token);
        }
    }

    // the mail export.  Every stored message is written to profiles/<login id>/<cluster>/mail_<player name>/<id, 8 digits>.mail as text
    //   "<id %08d>\n<game>.<galaxy>.<sender>\n<subject, string ids resolved>\nTIMESTAMP: <timestamp>\n<body>"
    // (opened with fopen "w": a text mode file); a file that cannot be opened counts as an error; the result is printed ("%d messages were saved to [%s].  %d errors occured.").
    // Without a player path (no login) nothing is written and nothing is printed; the waiting flag of the mail manager is cleared first either way.
    void finishWritingEmailsToDisk()
    {
        CuiPersistentMessageManager::setWaitingForBodiesToWriteEmailsToDisk(false);                        // 0, the first statement
        std::string loginId;
        std::string cluster;
        Unicode::String playerName;
        NetworkId playerId;
        if (!Game::getPlayerPath(loginId, cluster, playerName, playerId))
            return;

        const std::string directory = "profiles/" + loginId + "/" + cluster + "/" + "mail_" + Unicode::wideToNarrow(playerName) + "/";
        Os::createDirectories(directory.c_str());

        int saved = 0;
        int errors = 0;
        CuiPersistentMessageManager::DataVector messages;
        CuiPersistentMessageManager::getDataVector(messages);                                              // the map in id order
        for (size_t m = 0; m < messages.size(); ++m)
        {
            const CuiPersistentMessageManager::Data &message = messages[m];

            char number[128];
            std::snprintf(number, sizeof(number), "%08d", static_cast<int>(message.mailId));
            const std::string fileName = directory + number + "." + "mail";

            std::string text;
            text += number;
            text += '\n';
            // the chat address order game.galaxy.name: appends node +0x20 (game), '.', node +0x2c (galaxy), '.', node +0x14 (sender name)
            text += message.game;                                                                          // node +0x20
            text += '.';
            text += message.galaxy;                                                                        // node +0x2c
            text += '.';
            text += message.senderName;                                                                    // node +0x14
            text += '\n';
            text += Unicode::wideToNarrow(StringId::decodeString(Unicode::String(message.subject.begin(), message.subject.end())));   // node +0x4c
            text += '\n';
            char timestamp[128];
            std::snprintf(timestamp, sizeof(timestamp), "TIMESTAMP: %d", static_cast<int>(message.timestamp));   // node +0x68
            text += timestamp;
            text += '\n';
            text += Unicode::wideToNarrow(Unicode::String(message.body.begin(), message.body.end()));      // node +0x40

            std::FILE *const file = std::fopen(fileName.c_str(), "w");
            if (!file)                                                                                     // not open (vtable +4): an error
            {
                ++errors;
                continue;
            }
            std::fwrite(text.data(), 1, text.size(), file);                                                // vtable +0x18: the result is not looked at
            ++saved;                                                                                       // counted as saved once the file was open
            std::fclose(file);
        }

        char summary[128];
        std::snprintf(summary, sizeof(summary), "%d messages were saved to [%s].  %d errors occured.", saved, directory.c_str(), errors);
        CuiManagersHost::get().printConsole(summary);
    }
}

void ScreenHostsInternal::installManagersServices()
{
    if (s_installed)
        return;
    s_installed = true;
    CuiManagersHost::Services &s = CuiManagersHost::services();
    s.showEmptyMailConfirmation = &showEmptyMailConfirmation;
    s.closeEmptyMailConfirmation = &closeEmptyMailConfirmation;
    s.checkPlayerDatapadForWaypoint = &checkPlayerDatapadForWaypoint;
    s.getPlayerGroupMemberNames = &getPlayerGroupMemberNames;
    s.askConfirmDelete = &askConfirmDelete;
    s.showConfirmDelete = &showConfirmDelete;
    s.performAction = &performAction;
    s.finishWritingEmailsToDisk = &finishWritingEmailsToDisk;
    // the two mail command functions "mailSave" (the mail export) and "emptyMail" are bound by
    // CommandHandlers::install (the command table of CommandHandlers.cpp), not here: one binding per command function
}

void ScreenHostsInternal::removeManagersServices()
{
    if (!s_installed)
        return;
    s_installed = false;
    CuiManagersHost::services() = CuiManagersHost::Services();
    s_emptyMailBox = nullptr;
}

bool ScreenHostsInternal::isManagersServicesInstalled() { return s_installed; }
