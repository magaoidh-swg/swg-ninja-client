// NoRenderAppearance.h -- the appearance used for objects that have nothing to draw, and its template (IFF form 'NRND').
//
#ifndef SWG_SHARED_OBJECT_NORENDERAPPEARANCE_H
#define SWG_SHARED_OBJECT_NORENDERAPPEARANCE_H

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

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

SWG_ORIGINAL_LAYOUT(sizeof(NoRenderAppearance) == 0x54, "NoRenderAppearance is 0x54 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(NoRenderAppearanceTemplate) == 0x20, "NoRenderAppearanceTemplate is 0x20 bytes");

#endif
