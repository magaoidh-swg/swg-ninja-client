// TemplateLoadHelpers.cpp -- see TemplateLoadHelpers.h.
#include "TemplateLoadHelpers.h"
#include "ObjectTemplateSupport.h"
#include <stdexcept>
#include <vector>

namespace TemplateLoadHelpers
{
    std::string readDerv(Iff &file)
    {
        if (!file.enterForm()) throw std::runtime_error("DERV: expected a form");
        if (!file.enterChunk()) throw std::runtime_error("DERV: expected a chunk");
        std::string base = file.read_string();
        if (ObjectTemplateSupport::strictLoad() && file.getChunkLengthLeft() != 0)
            ObjectTemplateSupport::reportLoadProblem("DERV chunk has unread bytes");
        file.exitChunk();
        if (ObjectTemplateSupport::strictLoad() && file.getNumberOfBlocksLeft() != 0)
            ObjectTemplateSupport::reportLoadProblem("DERV form has unread blocks");
        file.exitForm();
        return base;
    }

    void missingBase(const char *templateName, const std::string &baseFilename)
    {
        // original: DEBUG_WARNING(base == NULL, ("was unable to load base template %s", baseFilename.c_str()))
        ObjectTemplateSupport::reportLoadProblem(std::string(templateName) + ": was unable to load base template " + baseFilename);
    }

    // enterForm(any) ; enterChunk(any) ; int32 count ; exitChunk
    static int enterCountedForm(Iff &file, const char *what)
    {
        if (!file.enterForm()) throw std::runtime_error(std::string(what) + ": expected a form");
        if (!file.enterChunk()) throw std::runtime_error(std::string(what) + ": expected the parameter count chunk");
        const int count = file.read_int32();
        if (ObjectTemplateSupport::strictLoad() && file.getChunkLengthLeft() != 0)
            ObjectTemplateSupport::reportLoadProblem(std::string(what) + ": parameter count chunk has unread bytes");
        file.exitChunk();
        if (count < 0) throw std::runtime_error(std::string(what) + ": negative parameter count");
        return count;
    }

    int enterParamForm(Iff &file) { return enterCountedForm(file, "template version form"); }
    int enterStructForm(Iff &file) { return enterCountedForm(file, "struct template form"); }

    void exitParamChunk(Iff &file, const char *className, const std::string &paramName)
    {
        if (ObjectTemplateSupport::strictLoad() && file.getChunkLengthLeft() != 0)
        {
            // Some tool-written assets pad parameter chunks with trailing zero bytes; that is benign and counted
            // separately, any other leftover is a finding.
            std::vector<uint8_t> rest(file.getChunkLengthLeft());
            file.read_bytes(&rest[0], rest.size());
            bool allZero = true;
            for (size_t i = 0; i < rest.size(); ++i) if (rest[i]) { allZero = false; break; }
            if (allZero)
                ObjectTemplateSupport::noteBenignPadding();
            else
                ObjectTemplateSupport::reportLoadProblem(std::string(className) + "::" + paramName + ": " +
                                                         std::to_string(rest.size()) + " unconsumed byte(s) in parameter chunk");
        }
        file.exitChunk();           // Iff::exitChunk(true): unread bytes are skipped
    }

    void exitFormChecked(Iff &file, const char *what)
    {
        if (ObjectTemplateSupport::strictLoad() && file.getNumberOfBlocksLeft() != 0)
            ObjectTemplateSupport::reportLoadProblem(std::string(what) + ": " + std::to_string(file.getNumberOfBlocksLeft()) +
                                                     " unread block(s) before leaving the form");
        file.exitForm();
    }

    void unknownParameter(Iff &, const char *className, const std::string &paramName)
    {
        // the original silently skips the chunk
        if (ObjectTemplateSupport::strictLoad())
            ObjectTemplateSupport::reportLoadProblem(std::string(className) + ": unknown parameter name '" + paramName + "'");
    }
}
