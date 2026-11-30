// AwayFromKeyBoardHost.cpp -- the production AwayFromKeyBoardManager::Host and the call of AwayFromKeyBoardManager::install
// which the client game setup makes.  Without the host every use of the manager that reads the player (the /afk chat command, the automatic away
// status, the instant message auto reply) dereferenced a null host; without the install the three user options ([ClientGame] AwayFromKeyBoardAuto /
// AwayFromKeyBoardResponseMessage / AwayFromKeyBoardMinutes) were never registered, so the options screen's values were not saved.
//
//   AwayFromKeyBoardManager::alter  GroundScene::alter calls it (GroundScene.cpp: updateTerrainAndWorld)
//   AwayFromKeyBoardManager::touch  CuiIoWin::processEvent / parseMessage touch it on every key, mouse button and mouse move (CuiIoWin::Services::touchAwayFromKeyboard)
#include "ScreenHostsInternal.h"

#include "AwayFromKeyBoardManager.h"
#include "CuiIoWin.h"
#include "CuiSystemMessageManager.h"
#include "CuiUtils.h"
#include "Game.h"
#include "LocalMachineOptionManager.h"
#include "PlayerObject.h"

namespace
{
    class ProductionAwayFromKeyBoardHost : public AwayFromKeyBoardManager::Host
    {
    public:
        uint32_t getSystemSeconds() override { return static_cast<uint32_t>(CuiUtils::GetSystemSeconds()); }
        bool hasPlayerObject() override { return Game::getPlayerObject() != nullptr; }
        bool isPlayerAwayFromKeyBoard() override
        {
            const PlayerObject *const player = Game::getPlayerObject();
            return player && player->isAwayFromKeyBoard();
        }
        void togglePlayerAwayFromKeyBoard() override
        {
            if (PlayerObject *const player = Game::getPlayerObject())
                player->toggleAwayFromKeyBoard();
        }
        Unicode::String localize(const StringId &id) override { return id.localize(); }
        void sendSystemMessage(const Unicode::String &text) override { CuiSystemMessageManager::sendFakeSystemMessage(text); }
    };
    ProductionAwayFromKeyBoardHost s_host;
}

// the host first (the manager's install localizes the default response message through it), then once; CuiIoWin's input events touch the manager
void ScreenHostsInternal::installAwayFromKeyBoardManager()
{
    AwayFromKeyBoardManager::setHost(&s_host);
    CuiIoWin::services().touchAwayFromKeyboard = []() {
        if (AwayFromKeyBoardManager::isInstalled())
            AwayFromKeyBoardManager::touch();
    };
    if (!AwayFromKeyBoardManager::isInstalled() && CurrentUserOptionManager::isInstalled())
        AwayFromKeyBoardManager::install();
}
