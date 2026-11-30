// SocialChatBinding.cpp -- the text of a received social reaches the chat windows (package).
#include "ScreenHostsInternal.h"

#include "Callback.h"
#include "CuiSocialsManager.h"
#include "SwgCuiChatWindow.h"

#include <vector>

namespace
{
    struct SocialForwarder
    {
        void onSocialReceived(const Unicode::String &text)
        {
            for (int sceneType = 0; sceneType < SwgCuiChatWindow::kSceneTypeCount; ++sceneType)
            {
                const std::vector<SwgCuiChatWindow *> windows = SwgCuiChatWindow::getWindows(sceneType);     // a copy: a window may be created or closed while the text is appended
                for (size_t i = 0; i < windows.size(); ++i)
                    windows[i]->onSocialReceived(text);
            }
        }
    };

    SocialForwarder s_forwarder;
    MessageDispatch::Callback s_callback;
    bool s_installed = false;
}

void ScreenHostsInternal::installSocialChatBinding()
{
    if (s_installed)
        return;
    s_callback.connect(s_forwarder, &SocialForwarder::onSocialReceived, static_cast<CuiSocialsManager::Messages::SocialReceived *>(nullptr));
    s_installed = true;
}

void ScreenHostsInternal::removeSocialChatBinding()
{
    if (!s_installed)
        return;
    s_callback.disconnect(s_forwarder, &SocialForwarder::onSocialReceived, static_cast<CuiSocialsManager::Messages::SocialReceived *>(nullptr));
    s_installed = false;
}

bool ScreenHostsInternal::isSocialChatBindingInstalled() { return s_installed; }
