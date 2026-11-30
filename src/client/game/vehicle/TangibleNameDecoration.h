// TangibleNameDecoration.h -- binds ClientObjectExternals::tangibleDecorateName: the prose decoration of an object's displayed name.
//
#ifndef SWG_CLIENT_GAME_VEHICLE_TANGIBLENAMEDECORATION_H
#define SWG_CLIENT_GAME_VEHICLE_TANGIBLENAMEDECORATION_H

#include "Unicode.h"

class TangibleObject;

namespace TangibleNameDecoration
{
    // the assignment of the result: `name` becomes StringId(table, key) formatted with `name` as the first variable
    void decorate(const TangibleObject &object, const char *table, const char *key, Unicode::String &name);

    // binds ClientObjectExternals::hooks().tangibleDecorateName to decorate (idempotent)
    void install();
}

#endif
