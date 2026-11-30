// AlarmScreenHost.cpp -- the production AlarmManager::Host: the in-game alarm clock over CuiUtils (time of day, date and duration text), the string variable expansion, the
// system message line and the audio player.
#include "AlarmManager.h"

#include "Audio.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiUtils.h"
#include "Game.h"
#include "ScreenHostsInternal.h"

namespace
{
    class ProductionAlarmHost : public AlarmManager::Host
    {
    public:
        uint32_t getSystemSeconds() override { return static_cast<uint32_t>(CuiUtils::GetSystemSeconds()); }
        int getTimeZoneDifferenceFromUTC() override { return static_cast<int>(CuiUtils::GetTimeZoneDifferenceFromUTC()); }
        Unicode::String formatDate(uint32_t seconds) override
        {
            Unicode::String text;
            CuiUtils::FormatDate(text, static_cast<time_t>(seconds));
            return text;
        }
        Unicode::String formatTimeDuration(int seconds, bool days, bool hours, bool minutes, bool secs, bool shortHand) override
        {
            Unicode::String text;
            CuiUtils::FormatTimeDuration(text, static_cast<time_t>(seconds), days, hours, minutes, secs, shortHand);
            return text;
        }
        Unicode::String localize(const StringId &id) override { return id.localize(); }
        Unicode::String process(const StringId &id, const AlarmManager::StringVariables &variables) override
        {
            CuiStringVariablesData data;
            data.digit_i = variables.digit_i;
            data.targetName = variables.targetName;
            Unicode::String result;
            CuiStringVariablesManager::process(id, data, result);
            return result;
        }
        void sendSystemMessage(const Unicode::String &text) override { CuiSystemMessageManager::sendFakeSystemMessage(text); }
        void playSound(const std::string &soundPath) override
        {
            if (Audio::isInstalled())
                Audio::playSound(soundPath.c_str());
        }
        void gameOptionChanged() override { Game::gameOptionChanged(); }   // runs the callback (the options window's pane refresh, installed)
    };

    ProductionAlarmHost s_alarmHost;
}

void ScreenHostsInternal::installAlarmHost() { AlarmManager::setHost(&s_alarmHost); }
void ScreenHostsInternal::removeAlarmHost() { if (AlarmManager::getHost() == &s_alarmHost) AlarmManager::setHost(nullptr); }
bool ScreenHostsInternal::isAlarmHostInstalled() { return AlarmManager::getHost() == &s_alarmHost; }

void ScreenHostsInternal::updateAlarms(float elapsedSeconds)
{
    if (AlarmManager::isInstalled() && AlarmManager::getHost() == &s_alarmHost)
        AlarmManager::alter(elapsedSeconds);
}
