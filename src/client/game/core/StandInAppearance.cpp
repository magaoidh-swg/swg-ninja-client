// see StandInAppearance.h
#include "StandInAppearance.h"

#include "CoreDiag.h"
#include "Iff.h"
#include "NoRenderAppearance.h"
#include "Tag.h"

#include <cstdio>

namespace
{
    std::map<std::string, int> s_replaced;
    int s_total = 0;

    class StandInTemplate : public AppearanceTemplate
    {
    public:
        explicit StandInTemplate(const char *name) : AppearanceTemplate(name) {}
        virtual Appearance *createAppearance() const { return new NoRenderAppearance(this); }
    };
}

AppearanceTemplate *StandInAppearance::create(const char *name, Iff *iff)
{
    const std::string tag = iff ? tagToString(iff->getCurrentName()) : std::string("????");
    if (s_replaced[tag]++ == 0)
    {
        char text[160];
        std::snprintf(text, sizeof(text) - 1, "appearance template kind '%s' (e.g. %s) has no reconstructed class: objects using it get an appearance with nothing to draw", tag.c_str(), name ? name : "?");
        text[sizeof(text) - 1] = 0;
        CoreDiag::unimplementedOnce(text);
    }
    ++s_total;
    return new StandInTemplate(name);
}

const std::map<std::string, int> &StandInAppearance::getReplacedCounts() { return s_replaced; }
int StandInAppearance::getTotalReplaced() { return s_total; }
void StandInAppearance::reset()
{
    s_replaced.clear();
    s_total = 0;
}
