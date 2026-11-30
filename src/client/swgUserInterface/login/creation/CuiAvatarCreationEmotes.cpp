#include "CuiAvatarCreationEmotes.h"
#include "Fatal.h"
#include "Random.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIManager.h"
#include "UINamespace.h"
#include "UIPage.h"
#include <cstring>

namespace
{
    struct EmoteGroup
    {
        int basePercent = 100;
        std::map<std::string, int> defaultWeights;
        std::map<std::string, CuiAvatarCreationEmotes::EmoteData> emotes;
        static void merge(const UIDataSource &source, std::map<std::string, int> &weights)
        {
            for (const UIData *data : source.GetDataList())
            {
                int weight = 1;
                data->GetPropertyInteger(UILowerString("weight"), weight);
                weights[data->GetName()] = weight;
            }
        }
        void setup(const UINamespace &source)
        {
            const UIDataSource *const def = dynamic_cast<const UIDataSource *>(source.GetChild("default"));
            defaultWeights.clear();
            basePercent = 100;
            if (def)
            {
                def->GetPropertyInteger(UILowerString("percent"), basePercent);
                merge(*def, defaultWeights);
            }
            auto &data = emotes["default"];
            data.createProfessionEmotes(defaultWeights);
            data.percent = basePercent;
            UIBaseObject::UIObjectList children;
            source.GetChildren(children);
            for (UIBaseObject *child : children)
            {
                const UIDataSource *const profession = dynamic_cast<const UIDataSource *>(child);
                if (!profession || _stricmp(profession->GetName().c_str(), "default") == 0) continue;
                std::map<std::string, int> weights(defaultWeights);
                merge(*profession, weights);
                auto &specific = emotes[profession->GetName()];
                specific.createProfessionEmotes(weights);
                if (!profession->GetPropertyInteger(UILowerString("percent"), specific.percent)) specific.percent = 100;
            }
        }
    };
    std::map<std::string, EmoteGroup> s_groups;
    int (*s_draw)() = nullptr;
}

void CuiAvatarCreationEmotes::EmoteData::createProfessionEmotes(const std::map<std::string, int> &weights)
{
    // Original does not clear old threshold nodes on reload.
    int current = 0;
    for (const auto &weight : weights)
    {
        map[current] = weight.first;
        current += weight.second;
    }
    maximum = current - 1;
    lastEmote.clear();
}
bool CuiAvatarCreationEmotes::EmoteData::findRandomEmote(std::string &result, bool skipLastResult) const
{
    // uses strict upper_bound of the cumulative *start* keys. This
    // unusual 2005 behavior can return no emote for the last weight interval.
    for (;;)
    {
        const int random = s_draw ? s_draw() : static_cast<int>(Random::random());
        const auto found = map.upper_bound(random % (maximum + 1));
        if (found == map.end()) return false;
        if (skipLastResult && found->second == lastEmote)
        {
            skipLastResult = false;
            continue;
        }
        lastEmote = result = found->second;
        return true;
    }
}
void CuiAvatarCreationEmotes::install()
{
    registerEmoteGroup("reject", true);
    registerEmoteGroup("accept", true);
    registerEmoteGroup("idle_face", true);
    registerEmoteGroup("idle_body", true);
}
void CuiAvatarCreationEmotes::remove() { s_groups.clear(); }
void CuiAvatarCreationEmotes::setRandomForTesting(int (*draw)()) { s_draw = draw; }
void CuiAvatarCreationEmotes::registerEmoteGroup(const std::string &group, bool reload)
{
    if (!reload && s_groups.find(group) != s_groups.end()) return;
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    const UINamespace *const source = root ? dynamic_cast<const UINamespace *>(root->GetObjectFromPath("/AvatarData.ProfessionSelectionEmotes", TUINamespace)) : nullptr;
    const UINamespace *const data = source ? dynamic_cast<const UINamespace *>(source->GetChild(group.c_str())) : nullptr;
    if (data) s_groups[group].setup(*data);
    else
    {
        Warning("Unable to find emote group for '%s'", group.c_str());
        auto &missing = s_groups[group];
        missing.defaultWeights.clear();
        missing.emotes.clear();
    }
}
bool CuiAvatarCreationEmotes::findRandomEmote(const std::string &group, const std::string &profession, std::string &emote)
{
    registerEmoteGroup(group, false);
    const auto selected = s_groups.find(group);
    if (selected == s_groups.end()) return false;
    auto found = selected->second.emotes.find(profession);
    if (found == selected->second.emotes.end()) found = selected->second.emotes.find("default");
    return found != selected->second.emotes.end() && found->second.findRandomEmote(emote);
}
