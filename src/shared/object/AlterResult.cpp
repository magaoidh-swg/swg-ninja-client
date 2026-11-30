// AlterResult.cpp -- see AlterResult.h.
#include "AlterResult.h"

#include <cstdio>
#include <cstring>

const float AlterResult::cms_keepNoAlter = 3.3e38f;   // 0x7f7843b0
const float AlterResult::cms_kill = 3.4e38f;          // 0x7f7fc99e

void AlterResult::incorporateAlterResult(float &accumulator, float newResult)
{
    if (newResult == cms_kill)
    {
        accumulator = cms_kill;
        return;
    }
    if (accumulator != cms_kill)
    {
        // original: pfVar1 = &accumulator; if (newResult <= accumulator) pfVar1 = &newResult; accumulator = *pfVar1;
        if (newResult <= accumulator)
            accumulator = newResult;
    }
}

void AlterResult::toString(char *buffer, int bufferSize, float result)
{
    const char *text = nullptr;
    if (result == 0.0f)
        text = "next ";
    else if (result == cms_keepNoAlter)
        text = "none ";
    else if (result == cms_kill)
        text = "kill ";
    if (text)
    {
        std::strcpy(buffer, text);   // the original copies the literal without a bound
        return;
    }
    _snprintf(buffer, static_cast<size_t>(bufferSize), "%5.2f", static_cast<double>(result));   // buffer, size, "%5.2f", result
    if (bufferSize > 0)
        buffer[bufferSize - 1] = '\0';
}
