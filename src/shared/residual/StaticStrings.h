// StaticStrings.h -- the namespace-scope `const std::string x("literal")` objects whose initialisers no other library reconstructs.
//
//
// 24 of the initialisers do not copy a literal but the char at in the zero-initialised tail of .data (.bss): the empty string that STLport's
// c_str() returns for a string without storage (the export has address-of and read references to it, no write), so those entries have the literal ""
// flagged in the table; the differential test runs the original initialiser and finds the empty string.  The second SharedObjectAttributes copy is the only large family; the first
// five or so of its constants are claimed by other indexes and are not in the table.
//
// StaticStringTable.inc is GENERATED (gen_strings_table.py).  staticString(i) is the std::string the i-th initialiser constructs; the objects
// are created on first use and live until process exit, like the originals.
#ifndef SWG_RESIDUAL_STATICSTRINGS_H
#define SWG_RESIDUAL_STATICSTRINGS_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace residual
{
    struct StaticStringSpec
    {
        uint32_t initAddr;      // address of the initialiser function
        uint32_t globalAddr;    // address of the std::string object it constructs
        const char *literal;
    };

    std::size_t staticStringCount();
    const StaticStringSpec &staticStringSpec(std::size_t index);
    const std::string &staticString(std::size_t index);                 // constructed on first use
    const std::string *findStaticString(uint32_t globalAddr);           // nullptr when no initialiser constructs that global
}

#endif
