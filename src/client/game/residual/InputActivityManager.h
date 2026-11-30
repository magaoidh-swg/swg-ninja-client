// InputActivityManager.h -- clientGame InputActivityManager: reports player inactivity to the server.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_INPUTACTIVITYMANAGER_H
#define SWG_CLIENT_GAME_RESIDUAL_INPUTACTIVITYMANAGER_H

class GameNetworkMessage;

class InputActivityManager
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool hasConnectionServerConnection() = 0;                                              // GameNetwork::getConnectionServerConnection != 0
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) = 0;       // GameNetwork::send
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static bool setInactive(bool inactive);   // the IoWinManager inactivity callback

    // reconstruction-only
    static bool isInstalled();
    static float getInactiveMinutes();        // registered as the "ClientGame" "inactivityTimerMinutes" option
    static void resetForTest();
    static void remove();                     // the ExitChain callback; public so the tests can run it without running the whole chain

private:
    InputActivityManager();
    ~InputActivityManager();
    InputActivityManager(InputActivityManager const &);
    InputActivityManager &operator=(InputActivityManager const &);
};

#endif
