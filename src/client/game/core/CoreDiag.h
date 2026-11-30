// CoreDiag.h -- logs "UNIMPLEMENTED: ..." once per distinct text and keeps the list (the world-render report prints it).
#ifndef SWG_CLIENT_GAME_CORE_COREDIAG_H
#define SWG_CLIENT_GAME_CORE_COREDIAG_H

#include <string>
#include <vector>

namespace CoreDiag
{
    void unimplementedOnce(const char *what);
    const std::vector<std::string> &getUnimplemented();
    void reset();
}

#endif
