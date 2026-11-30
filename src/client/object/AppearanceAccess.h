// AppearanceAccess.h -- access to the protected Appearance::getDpvsObject (vtable slot 44, in the base class) of OTHER appearances.
//
#ifndef SWG_CLIENT_OBJECT_APPEARANCEACCESS_H
#define SWG_CLIENT_OBJECT_APPEARANCEACCESS_H

#include "Appearance.h"

namespace DPVS { class Object; }

struct AppearanceDpvsAccess : public Appearance
{
    static DPVS::Object *get(const Appearance *appearance)
    {
        if (!appearance)
            return nullptr;
        DPVS::Object *(Appearance::*const function)() const = &AppearanceDpvsAccess::getDpvsObject;
        return (appearance->*function)();
    }

private:
    AppearanceDpvsAccess();   // never instantiated
};

#endif
