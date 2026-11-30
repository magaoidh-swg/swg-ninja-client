// AlarmManager.h -- the in-game alarm clock (up to 32 alarms, each with a message and one of five sounds).
//
#ifndef SWG_CLIENT_GAME_COMMAND_ALARMMANAGER_H
#define SWG_CLIENT_GAME_COMMAND_ALARMMANAGER_H

#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class AlarmManager
{
public:
    class Alarm;

    // The part of CuiStringVariablesData the alarm strings use: %DI (digit_i, the alarm id / the maximum) and %TT (targetName, the
    // remaining time text).
    struct StringVariables
    {
        StringVariables() : digit_i(0), targetName() {}
        int digit_i;
        Unicode::String targetName;
    };

    class Host
    {
    public:
        virtual ~Host() {}
        virtual uint32_t getSystemSeconds() = 0;                                                    // CuiUtils::GetSystemSeconds
        virtual int getTimeZoneDifferenceFromUTC() = 0;                                             // CuiUtils::GetTimeZoneDifferenceFromUTC
        virtual Unicode::String formatDate(uint32_t seconds) = 0;                                   // CuiUtils::FormatDate
        virtual Unicode::String formatTimeDuration(int seconds, bool days, bool hours, bool minutes, bool secs, bool shortHand) = 0;
        virtual Unicode::String localize(const StringId &id) = 0;                                   // StringId::localize
        virtual Unicode::String process(const StringId &id, const StringVariables &data) = 0;      // CuiStringVariablesManager::process
        virtual void sendSystemMessage(const Unicode::String &text) = 0;                            // CuiSystemMessageManager::sendFakeSystemMessage
        virtual void playSound(const std::string &soundPath) = 0;                                   // Audio::playSound
        virtual void gameOptionChanged() = 0;                                                       // Game::gameOptionChanged
    };

    static void setHost(Host *host);
    static Host *getHost();

    static const int invalidAlarmId = -1;

    static void install();
    static void remove();
    static bool isInstalled();

    static int addAlarmAt(int hour, int minute, const Unicode::String &message, int soundId, bool recurring);
    static int addAlarmIn(int hours, int minutes, const Unicode::String &message, int soundId, bool recurring);
    static bool removeAlarm(int alarmId);
    static bool snoozeAlarm(int alarmId, int hours, int minutes);
    static void alter(float deltaTime);
    static bool isAlarmIdValid(int alarmId);
    static bool isFull();
    static int getMaxAlarmCount();                                                                  // inlined constant (32)
    static void getAlarms(std::vector<int> &alarms);
    static int getAlarmCount();
    static void getAlarmExpireTimeString(int alarmId, Unicode::String &alarmExpireTimeString);
    static void getAlarmMessage(int alarmId, Unicode::String &alarmMessage);
    static int getSoundCount();
    static int getSecondsPerMinute();
    static int getSecondsPerHour();
    static int getSecondsPerDay();                                                                  // inlined (86400)
    static const std::vector<std::string> &getAlarmSounds();

    static void resetNextAlarmIdForTest();                                                          // test support = 0
};

class AlarmManager::Alarm
{
public:
    Alarm();
    void setId(int id) { m_id = id; }
    void setExpireTime(uint32_t expireTime) { m_expireTime = expireTime; }
    void setRecurTime(uint32_t recurTime) { m_recurTime = recurTime; }
    void setRecurTime(int hours, int minutes);
    void setRecurring(bool recurring) { m_recurring = recurring; }
    void setMessage(const Unicode::String &message) { m_message = message; }
    void setSoundId(int soundId) { m_soundId = soundId; }
    int getId() const { return m_id; }
    uint32_t getExpireTime() const { return m_expireTime; }
    bool isRecurring() const { return m_recurring; }
    void getExpireTimeString(Unicode::String &expireTimeString) const;
    void getTimeRemainingString(Unicode::String &timeRemainingString) const;
    void getMessage(Unicode::String &message) const { message = m_message; }
    int getSoundId() const { return m_soundId; }
    bool isExpired() const;
    void snooze(int hours, int minutes);
    void advance() { m_expireTime += m_recurTime; }

private:
    static int getSeconds(int hours, int minutes);

    int m_id;
    uint32_t m_expireTime;
    uint32_t m_recurTime;
    bool m_recurring;
    Unicode::String m_message;
    int m_soundId;
};

#endif
