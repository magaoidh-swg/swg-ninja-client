// NoRenderAppearance.cpp -- see NoRenderAppearance.h.
#include "NoRenderAppearance.h"

#include "AppearanceTemplateList.h"
#include "Iff.h"

NoRenderAppearance::NoRenderAppearance(const AppearanceTemplate *appearanceTemplate)
: Appearance(appearanceTemplate)
{
}

NoRenderAppearance::~NoRenderAppearance() {}

void NoRenderAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(TAG_STR("NRND"), &NoRenderAppearanceTemplate::create);
}

AppearanceTemplate *NoRenderAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new NoRenderAppearanceTemplate(name, iff);
}

NoRenderAppearanceTemplate::NoRenderAppearanceTemplate(const char *name, Iff *iff)
: AppearanceTemplate(name)
{
    iff->enterForm(TAG_STR("NRND"));
    iff->exitForm();
}

NoRenderAppearanceTemplate::~NoRenderAppearanceTemplate() {}

Appearance *NoRenderAppearanceTemplate::createAppearance() const
{
    return new NoRenderAppearance(this);
}
