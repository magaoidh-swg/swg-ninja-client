// AlarmManager.cpp -- reconstruction of the alarm clock (and the Alarm class
// See AlarmManager.h.
#include "AlarmManager.h"

#include "CuiStringIdsAlarm.h"
#include "ExitChain.h"

#include <cstring>

namespace
{
    typedef std::map<int, AlarmManager::Alarm> Alarms;

    Alarms *s_alarms = nullptr;
    int s_nextAlarmId = 0;
    bool s_installed = false;
    std::vector<std::string> s_alarmSounds;
    AlarmManager::Host *s_host = nullptr;

    const unsigned int cs_maxAlarms = 32;
    const int cs_secondsPerMinute = 60;
    const int cs_secondsPerHour = 3600;
    const int cs_secondsPerDay = 86400;

    // first id at or after the counter that is not used by an alarm
    int getNextAlarmId()
    {
        while (s_alarms->find(s_nextAlarmId) != s_alarms->end())
            ++s_nextAlarmId;
        return s_nextAlarmId;
    }

    void showMaximumReached()
    {
        AlarmManager::StringVariables data;
        data.digit_i = static_cast<int>(cs_maxAlarms);
        s_host->sendSystemMessage(s_host->process(CuiStringIdsAlarm::alarm_maximum_reached(), data));
    }
}

void AlarmManager::setHost(Host *host) { s_host = host; }
void AlarmManager::resetNextAlarmIdForTest() { s_nextAlarmId = 0; }
AlarmManager::Host *AlarmManager::getHost() { return s_host; }
bool AlarmManager::isInstalled() { return s_installed; }

void AlarmManager::install()
{
    s_installed = true;
    s_alarmSounds.clear();
    s_alarmSounds.push_back("sound/ui_alarm_clock1.snd");
    s_alarmSounds.push_back("sound/ui_alarm_clock2.snd");
    s_alarmSounds.push_back("sound/ui_alarm_clock3.snd");
    s_alarmSounds.push_back("sound/ui_alarm_clock4.snd");
    s_alarmSounds.push_back("sound/ui_alarm_clock5.snd");
    delete s_alarms;
    s_alarms = new Alarms;
    ExitChain::add(&AlarmManager::remove, "AlarmManager::remove", 0, false);
}

// the ExitChain callback; the next id counter is left alone
void AlarmManager::remove()
{
    if (s_alarms)
        s_alarms->clear();
    delete s_alarms;
    s_alarms = nullptr;
    s_alarmSounds.clear();
    s_installed = false;
}

int AlarmManager::addAlarmAt(int hour, int minute, const Unicode::String &message, int soundId, bool recurring)
{
    if (isFull())
    {
        showMaximumReached();
        return invalidAlarmId;
    }
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59)
    {
        s_host->sendSystemMessage(s_host->localize(CuiStringIdsAlarm::alarm_at_invalid()));
        return invalidAlarmId;
    }
    if (soundId < 0 || soundId > getSoundCount())
        return invalidAlarmId;

    Alarm alarm;
    // start of the current day in local time (unsigned arithmetic like the original)
    const uint32_t now = s_host->getSystemSeconds();
    const int timeZoneDifference = s_host->getTimeZoneDifferenceFromUTC();
    const uint32_t startOfDay = ((now - static_cast<uint32_t>(timeZoneDifference)) / static_cast<uint32_t>(cs_secondsPerDay)) * static_cast<uint32_t>(cs_secondsPerDay) +
                                static_cast<uint32_t>(timeZoneDifference);
    // the "hour - 1" is in the original too
    uint32_t expireTime = static_cast<uint32_t>((hour * cs_secondsPerMinute + minute) * cs_secondsPerMinute - cs_secondsPerHour) + startOfDay;
    if (expireTime < now)
        expireTime = static_cast<uint32_t>(((hour + 23) * cs_secondsPerMinute + minute) * cs_secondsPerMinute) + startOfDay;   // tomorrow
    alarm.setExpireTime(expireTime);
    alarm.setRecurTime(static_cast<uint32_t>(cs_secondsPerDay));
    alarm.setId(getNextAlarmId());
    alarm.setMessage(message);
    alarm.setSoundId(soundId);
    alarm.setRecurring(recurring);
    s_alarms->insert(std::make_pair(alarm.getId(), alarm));
    return alarm.getId();
}

int AlarmManager::addAlarmIn(int hours, int minutes, const Unicode::String &message, int soundId, bool recurring)
{
    if (isFull())
    {
        showMaximumReached();
        return invalidAlarmId;
    }
    if (hours < 0 || hours > 8760 || minutes < 0 || minutes > 60)
    {
        s_host->sendSystemMessage(s_host->localize(CuiStringIdsAlarm::alarm_in_invalid()));
        return invalidAlarmId;
    }
    if (soundId < 0 || soundId > getSoundCount())
        return invalidAlarmId;

    Alarm alarm;
    alarm.setId(getNextAlarmId());
    alarm.snooze(hours, minutes);
    alarm.setRecurTime(hours, minutes);
    alarm.setMessage(message);
    alarm.setSoundId(soundId);
    alarm.setRecurring(recurring);
    s_alarms->insert(std::make_pair(alarm.getId(), alarm));
    return alarm.getId();
}

bool AlarmManager::removeAlarm(int alarmId)
{
    Alarms::iterator it = s_alarms->find(alarmId);
    if (it == s_alarms->end())
        return false;
    s_alarms->erase(it);
    return true;
}

bool AlarmManager::snoozeAlarm(int alarmId, int hours, int minutes)
{
    Alarms::iterator it = s_alarms->find(alarmId);
    if (it != s_alarms->end())
    {
        it->second.snooze(hours, minutes);
        return true;
    }
    StringVariables data;
    data.digit_i = alarmId;
    s_host->sendSystemMessage(s_host->process(CuiStringIdsAlarm::alarm_id_invalid(), data));
    return false;
}

// the first expired alarm (lowest id) is signalled; at most one per call
void AlarmManager::alter(float)
{
    for (Alarms::iterator it = s_alarms->begin(); it != s_alarms->end(); ++it)
    {
        if (!it->second.isExpired())
            continue;

        StringVariables data;
        data.digit_i = it->second.getId();
        Unicode::String expired = s_host->process(CuiStringIdsAlarm::alarm_expired(), data);
        expired.append(1, static_cast<Unicode::unicode_char_t>(' '));
        Unicode::String message;
        it->second.getMessage(message);
        expired.append(message);
        s_host->sendSystemMessage(expired);

        const int soundId = it->second.getSoundId();
        if (soundId >= 0 && soundId < getSoundCount())
            s_host->playSound(s_alarmSounds[static_cast<size_t>(soundId)]);

        if (it->second.isRecurring())
            it->second.advance();
        else
            s_alarms->erase(it);
        s_host->gameOptionChanged();
        break;
    }
}

void AlarmManager::getAlarms(std::vector<int> &alarms)
{
    alarms.clear();
    alarms.reserve(s_alarms->size());
    for (Alarms::const_iterator it = s_alarms->begin(); it != s_alarms->end(); ++it)
        alarms.push_back(it->first);
}

int AlarmManager::getAlarmCount() { return static_cast<int>(s_alarms->size()); }
bool AlarmManager::isAlarmIdValid(int alarmId) { return s_alarms->find(alarmId) != s_alarms->end(); }
bool AlarmManager::isFull() { return s_alarms->size() == cs_maxAlarms; }
int AlarmManager::getMaxAlarmCount() { return static_cast<int>(cs_maxAlarms); }
int AlarmManager::getSoundCount() { return static_cast<int>(s_alarmSounds.size()); }
int AlarmManager::getSecondsPerMinute() { return cs_secondsPerMinute; }
int AlarmManager::getSecondsPerHour() { return cs_secondsPerHour; }
int AlarmManager::getSecondsPerDay() { return cs_secondsPerDay; }
const std::vector<std::string> &AlarmManager::getAlarmSounds() { return s_alarmSounds; }

void AlarmManager::getAlarmExpireTimeString(int alarmId, Unicode::String &alarmExpireTimeString)
{
    Alarms::iterator it = s_alarms->find(alarmId);
    if (it != s_alarms->end())
        it->second.getExpireTimeString(alarmExpireTimeString);
    else
        alarmExpireTimeString.clear();
}

void AlarmManager::getAlarmMessage(int alarmId, Unicode::String &alarmMessage)
{
    Alarms::iterator it = s_alarms->find(alarmId);
    if (it != s_alarms->end())
        it->second.getMessage(alarmMessage);
    else
        alarmMessage.clear();
}

// ----------------------------------------------------------------------------------------------------------------------------------
// AlarmManager::Alarm

AlarmManager::Alarm::Alarm() : m_id(invalidAlarmId), m_expireTime(s_host->getSystemSeconds()), m_recurTime(0), m_recurring(false), m_message(), m_soundId(-1) {}

void AlarmManager::Alarm::setRecurTime(int hours, int minutes) { m_recurTime = static_cast<uint32_t>(getSeconds(hours, minutes)); }

// minutes * 60 + hours * 3600
int AlarmManager::Alarm::getSeconds(int hours, int minutes) { return getSecondsPerMinute() * minutes + getSecondsPerHour() * hours; }

void AlarmManager::Alarm::snooze(int hours, int minutes) { m_expireTime += static_cast<uint32_t>(getSeconds(hours, minutes)); }

// not (now < expire), unsigned
bool AlarmManager::Alarm::isExpired() const { return !(s_host->getSystemSeconds() < m_expireTime); }

void AlarmManager::Alarm::getTimeRemainingString(Unicode::String &timeRemainingString) const
{
    timeRemainingString.clear();
    const int seconds = static_cast<int>(m_expireTime - s_host->getSystemSeconds());
    timeRemainingString = s_host->formatTimeDuration(seconds, false, true, true, false, true);
}

void AlarmManager::Alarm::getExpireTimeString(Unicode::String &expireTimeString) const
{
    expireTimeString.clear();
    expireTimeString = s_host->localize(CuiStringIdsAlarm::alarm_id_expires());

    expireTimeString.append(1, static_cast<Unicode::unicode_char_t>(' '));
    expireTimeString.append(s_host->formatDate(m_expireTime));

    Unicode::String timeRemaining;
    getTimeRemainingString(timeRemaining);
    StringVariables data;
    data.targetName = timeRemaining;
    expireTimeString.append(1, static_cast<Unicode::unicode_char_t>(' '));
    expireTimeString.append(s_host->process(CuiStringIdsAlarm::alarm_remaining(), data));

    if (m_recurring)
    {
        expireTimeString.append(1, static_cast<Unicode::unicode_char_t>(' '));
        expireTimeString.append(s_host->localize(CuiStringIdsAlarm::alarm_recurring()));
    }

    expireTimeString.append(1, static_cast<Unicode::unicode_char_t>(' '));
    expireTimeString.append(m_message);
}
