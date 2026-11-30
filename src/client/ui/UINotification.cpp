// UINotification.cpp -- see UINotification.h.
#include "UINotification.h"

#include <algorithm>

UINotificationServer::UINotificationServer() : mListeners(nullptr), mListenersPendingAdd(nullptr), mListenersPendingRemove(nullptr), mNotifying(false)
{
}

UINotificationServer::~UINotificationServer()
{
    delete mListeners;
    mListeners = nullptr;
    delete mListenersPendingAdd;
    mListenersPendingAdd = nullptr;
    delete mListenersPendingRemove;
    mListenersPendingRemove = nullptr;
}

void UINotificationServer::Listen(UINotification *listener)
{
    if (!listener)
        return;
    if (!mListeners)
        mListeners = new ListenerMap;
    if (mNotifying)
    {
        if (mListenersPendingRemove)
        {
            ListenerVector::iterator it = std::find(mListenersPendingRemove->begin(), mListenersPendingRemove->end(), listener);
            if (it != mListenersPendingRemove->end())
            {
                mListenersPendingRemove->erase(it);
                return;
            }
        }
        if (!mListenersPendingAdd)
            mListenersPendingAdd = new ListenerMap;
        (*mListenersPendingAdd)[listener] = false;
    }
    else
        (*mListeners)[listener] = false;
}

// while a notification runs the listener is also entered into the live map (the original does not return after the pending add)
void UINotificationServer::ListenPerFrame(UINotification *listener)
{
    if (!listener)
        return;
    if (!mListeners)
        mListeners = new ListenerMap;
    if (mNotifying)
    {
        if (mListenersPendingRemove)
        {
            ListenerVector::iterator it = std::find(mListenersPendingRemove->begin(), mListenersPendingRemove->end(), listener);
            if (it != mListenersPendingRemove->end())
            {
                mListenersPendingRemove->erase(it);
                return;
            }
        }
        if (!mListenersPendingAdd)
            mListenersPendingAdd = new ListenerMap;
        (*mListenersPendingAdd)[listener] = true;
    }
    (*mListeners)[listener] = true;
}

// a null listener is ignored; while notifying the removal is deferred into a sorted vector
void UINotificationServer::StopListening(UINotification *listener)
{
    if (!listener)
        return;
    if (mNotifying)
    {
        if (!mListenersPendingRemove)
            mListenersPendingRemove = new ListenerVector;
        ListenerVector::iterator upper = std::upper_bound(mListenersPendingRemove->begin(), mListenersPendingRemove->end(), listener);
        mListenersPendingRemove->insert(upper, listener);
    }
    else if (mListeners)
        mListeners->erase(listener);
}

void UINotificationServer::SendNotification(UINotification::Code code, UIBaseObject *context, bool repeating)
{
    if (!mListeners || mNotifying || mListeners->empty())
        return;
    mNotifying = true;
    for (ListenerMap::iterator it = mListeners->begin(); it != mListeners->end(); ++it)
    {
        const bool perFrame = it->second;
        if (perFrame && repeating)
            continue;
        UINotification *const notification = it->first;
        if (!notification)
            continue;
        if (mListenersPendingRemove && !mListenersPendingRemove->empty() &&
            std::binary_search(mListenersPendingRemove->begin(), mListenersPendingRemove->end(), notification))
            continue;
        notification->Notify(this, context, code);
    }
    if (mListenersPendingRemove && !mListenersPendingRemove->empty())
    {
        for (ListenerVector::const_iterator it = mListenersPendingRemove->begin(); it != mListenersPendingRemove->end(); ++it)
            mListeners->erase(*it);
        delete mListenersPendingRemove;
        mListenersPendingRemove = nullptr;
    }
    if (mListenersPendingAdd && !mListenersPendingAdd->empty())
    {
        for (ListenerMap::iterator it = mListenersPendingAdd->begin(); it != mListenersPendingAdd->end(); ++it)
            (*mListeners)[it->first] = it->second;
        delete mListenersPendingAdd;
        mListenersPendingAdd = nullptr;
    }
    mNotifying = false;
}

bool UINotificationServer::HasListener(const UINotification &listener, bool &pendingAdd, bool &pendingRemove) const
{
    UINotification *const key = const_cast<UINotification *>(&listener);
    const bool primary = mListeners && mListeners->find(key) != mListeners->end();
    pendingAdd = mListenersPendingAdd && mListenersPendingAdd->find(key) != mListenersPendingAdd->end();
    pendingRemove = mListenersPendingRemove && std::find(mListenersPendingRemove->begin(), mListenersPendingRemove->end(), key) != mListenersPendingRemove->end();
    return primary;
}
