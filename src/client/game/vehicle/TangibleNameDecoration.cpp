// TangibleNameDecoration.cpp -- see TangibleNameDecoration.h.
#include "TangibleNameDecoration.h"

#include "ClientObjectExternals.h"
#include "CuiStringVariablesManager.h"
#include "StringId.h"

void TangibleNameDecoration::decorate(const TangibleObject &, const char *table, const char *key, Unicode::String &name)
{
    // the prose formatter fills an empty result string, then the result is assigned to the name
    Unicode::String result;
    CuiStringVariablesManager::process(StringId(table, key), name, Unicode::String(), Unicode::String(), result);
    name = result;
}

void TangibleNameDecoration::install()
{
    ClientObjectExternals::hooks().tangibleDecorateName = &TangibleNameDecoration::decorate;
}
