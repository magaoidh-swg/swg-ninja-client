// TemplateLoadHelpers.h -- the Iff choreography shared by every generated load().
//
//   Each helper factors out a run of Iff calls that is repeated verbatim in all 33 loaders of the original
//   (SharedObjectTemplate::load, SharedTangibleObjectTemplate::load ... and the
//   struct loaders):
//     readDerv:         enterForm(any) ; enterChunk(any) ; read string (base template filename) ; exitChunk ; exitForm
//     enterParamForm:   enterForm(any) ; enterChunk(any) ; int32 parameter count ; exitChunk
//     per parameter:    enterChunk(any) ; read_string(name) ; dispatch on name ; exitChunk(true)
//   `exitChunk(true)` in the original ignores unread bytes and the dispatch silently skips unknown names.  The helpers
//   below preserve that and, only when ObjectTemplateSupport::strictLoad() is on, record both conditions as load
//   problems (used by the census tests).
//   The original leaves the outermost forms entered when load() returns; this code exits every form it entered so the
//   Iff can be checked for unread blocks (strict mode) -- the parsed data is identical.
#ifndef SWG_SHARED_TEMPLATELOADHELPERS_H
#define SWG_SHARED_TEMPLATELOADHELPERS_H

#include "Iff.h"
#include <string>

namespace TemplateLoadHelpers
{
    const Tag TAG_DERV = TAG_STR("DERV");

    std::string readDerv(Iff &file);
    void missingBase(const char *templateName, const std::string &baseFilename);
    int  enterParamForm(Iff &file);          // version form: returns the parameter count
    int  enterStructForm(Iff &file);         // struct form (no DERV/version handling)
    void exitParamChunk(Iff &file, const char *className, const std::string &paramName);
    void exitFormChecked(Iff &file, const char *what);
    void unknownParameter(Iff &file, const char *className, const std::string &paramName);
}

#endif
