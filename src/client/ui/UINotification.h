// UINotification.h -- the observer pair of the UI library: UINotification (the listener interface) and UINotificationServer (the observed side).
#ifndef SWG_CLIENT_UI_UINOTIFICATION_H
#define SWG_CLIENT_UI_UINOTIFICATION_H

#include <map>
#include <vector>

class UIBaseObject;
class UINotificationServer;

class UINotification
{
public:
    enum Code
    {
        ObjectChanged = 0,
        ChildAdded = 1,
        ChildRemoved = 2,
        ChildChanged = 3,
        TableSizeChanged = 4,
        TableDataChanged = 5,
        TableSortingChanged = 6,
        TableColumnsChanged = 7
    };

    UINotification() {}
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode) = 0;
    virtual ~UINotification() {}
};

class UINotificationServer
{
public:
    UINotificationServer();
    virtual ~UINotificationServer();

    void Listen(UINotification *);
    void ListenPerFrame(UINotification *);
    void StopListening(UINotification *);
    void SendNotification(UINotification::Code code, UIBaseObject *context, bool repeating = false);
    bool HasListener(const UINotification &, bool &pendingAdd, bool &pendingRemove) const;
    bool IsNotifying() const { return mNotifying; }
    // Reconstruction diagnostics, no original counterpart: the listeners (UIClock: the per frame listeners of the UI), for the "[perf]" probe
    size_t GetListenerCount() const { return (mListeners ? mListeners->size() : 0) + (mListenersPendingAdd ? mListenersPendingAdd->size() : 0); }

private:
    UINotificationServer(const UINotificationServer &);
    UINotificationServer &operator=(const UINotificationServer &);

    typedef std::map<UINotification *, bool> ListenerMap;
    typedef std::vector<UINotification *> ListenerVector;
    ListenerMap *mListeners;
    ListenerMap *mListenersPendingAdd;
    ListenerVector *mListenersPendingRemove;
    bool mNotifying;
};

#endif
