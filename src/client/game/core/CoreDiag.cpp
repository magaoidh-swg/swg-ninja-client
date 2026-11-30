#include "CoreDiag.h"

#include "UtilityDiag.h"

#include <algorithm>

namespace
{
    std::vector<std::string> s_list;
}

void CoreDiag::unimplementedOnce(const char *what)
{
    if (std::find(s_list.begin(), s_list.end(), what) != s_list.end())
        return;
    s_list.push_back(what);
    UtilityDiag::unimplemented(what);
}

const std::vector<std::string> &CoreDiag::getUnimplemented() { return s_list; }
void CoreDiag::reset() { s_list.clear(); }
