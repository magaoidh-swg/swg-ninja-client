#include "SnapshotDiag.h"

#include "UtilityDiag.h"

#include <algorithm>

namespace
{
    std::vector<std::string> s_list;
}

void SnapshotDiag::unimplementedOnce(const char *what)
{
    if (std::find(s_list.begin(), s_list.end(), what) != s_list.end())
        return;
    s_list.push_back(what);
    UtilityDiag::unimplemented(what);
}

const std::vector<std::string> &SnapshotDiag::getUnimplemented() { return s_list; }
void SnapshotDiag::reset() { s_list.clear(); }
