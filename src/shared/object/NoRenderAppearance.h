// NoRenderAppearance.h -- the appearance used for objects that have nothing to draw, and its template (IFF form 'NRND').
//
#ifndef SWG_SHARED_OBJECT_NORENDERAPPEARANCE_H
#define SWG_SHARED_OBJECT_NORENDERAPPEARANCE_H

#include "Appearance.h"
#include "AppearanceTemplate.h"

class NoRenderAppearance : public Appearance
{
public:
    explicit NoRenderAppearance(const AppearanceTemplate *appearanceTemplate);
    virtual ~NoRenderAppearance();

private:
    NoRenderAppearance();
    NoRenderAppearance(const NoRenderAppearance &);
    NoRenderAppearance &operator=(const NoRenderAppearance &);
};

class NoRenderAppearanceTemplate : public AppearanceTemplate
{
public:
    static void install();
    static AppearanceTemplate *create(const char *name, Iff *iff);

    NoRenderAppearanceTemplate(const char *name, Iff *iff);
    virtual ~NoRenderAppearanceTemplate();
    virtual Appearance *createAppearance() const;
};

#if defined(_M_IX86)
static_assert(sizeof(NoRenderAppearance) == 0x54, "NoRenderAppearance is 0x54 bytes");
static_assert(sizeof(NoRenderAppearanceTemplate) == 0x20, "NoRenderAppearanceTemplate is 0x20 bytes");
#endif

#endif
