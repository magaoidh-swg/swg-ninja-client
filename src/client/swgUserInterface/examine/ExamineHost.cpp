// ExamineHost.cpp -- see ExamineHost.h.  The default Host reports every missing service as UNIMPLEMENTED (once) and answers "nothing there".
#include "ExamineHost.h"

#include "BadgeManager.h"
#include "GameMessages.h"
#include "GameNetwork.h"

#include <algorithm>
#include <cstdio>

namespace
{
    ExamineHost::Host s_defaultHost;
    ExamineHost::Host *s_host = &s_defaultHost;
    std::vector<std::string> s_reports;

    void report(const char *what)
    {
        if (std::find(s_reports.begin(), s_reports.end(), what) == s_reports.end())
        {
            s_reports.push_back(what);
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
        }
    }
}

ExamineHost::Host &ExamineHost::host()
{
    return *s_host;
}

void ExamineHost::setHost(Host *host)
{
    s_host = host ? host : &s_defaultHost;
}

const std::vector<std::string> &ExamineHost::unimplementedReports()
{
    return s_reports;
}

void ExamineHost::clearUnimplementedReports()
{
    s_reports.clear();
}

bool ExamineHost::Host::isProfanityFiltered()
{
    report("ExamineHost::isProfanityFiltered (Game::isProfanityFiltered): false");
    return false;
}

Unicode::String ExamineHost::Host::filterText(const Unicode::String &text)
{
    report("ExamineHost::filterText (TextManager::filterText): text unchanged");
    return text;
}

void ExamineHost::Host::requestBiography(PlayerObject &)
{
    report("ExamineHost::requestBiography (PlayerObject::requestBiography)");
}

void ExamineHost::Host::requestBadges(PlayerObject &)
{
    report("ExamineHost::requestBadges (PlayerObject::requestBadges)");
}

Unicode::String ExamineHost::Host::getBiography(const PlayerObject &)
{
    report("ExamineHost::getBiography (PlayerObject +0x3f8): empty");
    return Unicode::String();
}

void ExamineHost::Host::sendGuildRequest(const NetworkId &id)
{
    // GuildRequestMessage through GameNetwork::send
    if (!GameNetwork::isInstalled())
    {
        report("ExamineHost::sendGuildRequest (GuildRequestMessage + GameNetwork::send): GameNetwork is not installed, nothing is sent");
        return;
    }
    GameNetwork::send(GuildRequestMessage(id.getValue()), true);
}

std::vector<Unicode::String> ExamineHost::Host::getBadgeDescriptions(const std::vector<uint32_t> &bitmasks)
{
    // BadgeManager is part of this package: a Host only overrides it for tests
    if (!BadgeManager::isInstalled())
        report("ExamineHost::getBadgeDescriptions: BadgeManager::install (a step of CuiManagerManager::install) did not run: no badges");
    return BadgeManager::getBadgeDescriptions(bitmasks);
}

Unicode::String ExamineHost::Host::getGameObjectTypeName(const ClientObject &)
{
    report("ExamineHost::getGameObjectTypeName (GameObjectTypes::getLocalizedName): empty");
    return Unicode::String();
}

bool ExamineHost::Host::formatDraftSchematic(ClientObject &, Unicode::String &, Unicode::String &, Unicode::String &, int &)
{
    report("ExamineHost::formatDraftSchematic (DraftSchematicManager::formatDescriptionIfNewer): nothing formatted");
    return false;
}

bool ExamineHost::Host::formatUnloadedObject(const NetworkId &, Unicode::String &)
{
    report("ExamineHost::formatUnloadedObject: nothing formatted");
    return false;
}

void ExamineHost::Host::formatDebugInfo(Object &, Unicode::String &)
{
    report("ExamineHost::formatDebugInfo (ObjectAttributeManager::formatDebugInfo): empty");
}
