// datatable_test -- DataTable / DataTableColumnType / DataTableManager / DataTableCell pools.
//
// Version 0000 and 0001 tables built in memory: default-cell sharing, enum/bool/hash/'z' columns, comment and unknown columns
// carrying no data, lookup-by-name, default values, search indexes, error paths, reload/callbacks and the cell pool accounting
// (the live cell count returns to zero when the manager is removed).
#include "CrcStrings.h"
#include "PerThreadData.h"
#include "Log.h"
#include "TestSupport.h"
#include "DataTableManager.h"
#include "DataTableCell.h"
#include "SetupSharedUtility.h"
#include "CrcName.h"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace iffw;

// ---------------------------------------------------------------------------------------------------------------------
// synthetic builders
static std::string dtii(const char *version, const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::string &rowsPayload, int nrows, bool typesAsInts)
{
    std::string colsP; le32(colsP, (uint32_t)cols.size()); for (size_t i = 0; i < cols.size(); ++i) cstr(colsP, cols[i]);
    std::string typeP;
    for (size_t i = 0; i < types.size(); ++i)
    {
        if (typesAsInts) le32(typeP, (uint32_t)atoi(types[i].c_str())); else cstr(typeP, types[i]);
    }
    std::string rowsP; le32(rowsP, (uint32_t)nrows); rowsP += rowsPayload;
    return form("DTII", form(version, chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
}

// ---------------------------------------------------------------------------------------------------------------------
static void testSynthetic()
{
    printf("-- synthetic DataTable tests\n");
    UtilityDiag::setRecording(true);
    LayeredProvider prov;
    IffSource::setProvider(&prov);

    // ---- version 0000: TYPE chunk is a list of ints 0=int 1=float 2=string
    {
        std::string rows;
        // row0: 0 0.0 ""   (all defaults)   row1: 7 2.5 "hi"   row2: 7 0.0 "hi"   row3: 0 2.5 ""
        le32(rows, 0); lef(rows, 0.0f); cstr(rows, "");
        le32(rows, 7); lef(rows, 2.5f); cstr(rows, "hi");
        le32(rows, 7); lef(rows, 0.0f); cstr(rows, "hi");
        le32(rows, 0); lef(rows, 2.5f); cstr(rows, "");
        prov.files["datatables/v0.iff"] = dtii("0000", {"a", "b", "c"}, {"0", "1", "2"}, rows, 4, true);
    }
    // ---- version 0001 with the full set of specifiers
    {
        std::vector<std::string> cols = {"i5", "f", "s", "bb", "hh", "ee", "zz", "cc", "qq", "pp", "idup", "bt"};
        std::vector<std::string> types = {"i[5]", "f[0.5]", "s", "b[1]", "h[hello]", "e(a=1,b=2,c=40)[b]", "z(datatables/enum.iff)[two]",
                                          "c", "q", "p", "I", "b"};
        // bytes per row: i5(int) f(float) s(str) bb(int) hh(int) ee(int) zz(int) [cc, qq: none] pp(str) i5dup(int) bt(int)
        std::string rows;
        auto row = [&](int i5, float f, const char *s, int b, int h, int e, int z, const char *p, int i5b, int bt) {
            le32(rows, (uint32_t)i5); lef(rows, f); cstr(rows, s); le32(rows, (uint32_t)b); le32(rows, (uint32_t)h);
            le32(rows, (uint32_t)e); le32(rows, (uint32_t)z); cstr(rows, p); le32(rows, (uint32_t)i5b); le32(rows, (uint32_t)bt);
        };
        row(5, 0.5f, "", 1, 0, 2, 20, "", 0, 0);              // everything equals the column default
        row(9, -1.0f, "str", 0, 1234, 40, 10, "n|1|v|$|", 3, 1);
        row(5, 0.5f, "str", 1, 0, 2, 20, "", 0, 1);
        prov.files["datatables/v1.iff"] = dtii("0001", cols, types, rows, 3, false);
    }
    // enumeration table used by the 'z' column: col0 key (padded), col1 value
    {
        std::string rows;
        cstr(rows, "  one "); le32(rows, 10);
        cstr(rows, "two"); le32(rows, 20);
        cstr(rows, "three\t"); le32(rows, 30);
        prov.files["datatables/enum.iff"] = dtii("0001", {"k", "v"}, {"s", "i"}, rows, 3, false);
    }

    DataTableManager::install(true);
    CHECK(DataTableManager::isInstalled(), "installed");
    CHECK_FATAL(DataTableManager::install(true), "already installed");
    CHECK(DataTableManager::open("datatables/none.iff") == nullptr, "missing file -> NULL");
    CHECK(DataTableManager::getTable("datatables/none.iff", true) == nullptr, "getTable missing -> NULL");

    // ---- v0000
    {
        DataTable *t = DataTableManager::getTable("datatables/v0.iff", true);
        CHECK(t != nullptr, "open v0");
        if (t)
        {
            CHECK(t->getNumRows() == 4 && t->getNumColumns() == 3, "v0 shape");
            CHECK(t->getDataTypeForColumn(0).getTypeSpecString() == "i" && t->getDataTypeForColumn(1).getTypeSpecString() == "f" &&
                  t->getDataTypeForColumn(2).getTypeSpecString() == "s", "v0 types map 0/1/2 -> i/f/s");
            CHECK(t->getIntValue(0, 1) == 7 && t->getIntValue("a", 2) == 7 && t->getIntValue("a", 0) == 0, "int cells");
            CHECK(t->getFloatValue(1, 1) == 2.5f && t->getFloatValue("b", 3) == 2.5f && t->getFloatValue("b", 0) == 0.0f, "float cells");
            CHECK(t->getStringValue(2, 1) == "hi" && t->getStringValue("c", 0).empty(), "string cells");
            CHECK(t->getCell(0, 0) == t->getCell(0, 3), "default int cell is shared");
            CHECK(t->getCell(0, 1) != t->getCell(0, 2), "non-default cells are distinct objects");
            CHECK(t->getCell(0, 0) == t->getDataTypeForColumn(0).getDefaultCell(), "default cell owned by the column type");
            CHECK(t->findColumnNumber("b") == 1 && t->findColumnNumber("zz") == -1, "findColumnNumber");
            CHECK(t->doesColumnExist("c") && !t->doesColumnExist("d"), "doesColumnExist");
            CHECK(t->getIntDefaultForColumn(0) == 0 && t->getFloatDefaultForColumn("b") == 0.0f && t->getStringDefaultForColumn(2).empty(), "v0 defaults");
            CHECK(t->searchColumnInt(0, 7) == 1 && t->searchColumnInt(0, 99) == -1, "searchColumnInt returns first matching row");
            CHECK(t->searchColumnFloat(1, 2.5f) == 1 && t->searchColumnFloat(1, 0.0f) == 0, "searchColumnFloat");
            CHECK(t->searchColumnString(2, "hi") == 1 && t->searchColumnString(2, "") == 0 && t->searchColumnString(2, "nope") == -1, "searchColumnString");
            CHECK(t->searchColumnInt(0, 7) == 1, "second search uses the cached index");
            std::vector<int> ic; t->getIntColumn("a", ic);
            std::vector<uint32_t> uc; t->getIntColumn(0, uc);
            std::vector<float> fc; t->getFloatColumn(1, fc);
            std::vector<std::string> sc; t->getStringColumn("c", sc);
            CHECK(ic == std::vector<int>({0, 7, 7, 0}) && uc.size() == 4 && uc[1] == 7 && fc.size() == 4 && fc[3] == 2.5f && sc.size() == 4 && sc[2] == "hi", "column getters");
            CHECK_FATAL(t->getIntValue(0, 4), "bad row index");
            CHECK_FATAL(t->getIntValue(3, 0), "bad column index");
            CHECK_FATAL(t->getIntValue("nosuch", 0), "no column named");
            CHECK_FATAL(t->getFloatValue(0, 0), "not a float cell");
        }
    }

    // ---- v0001
    {
        DataTable *t = DataTableManager::getTable("datatables/v1.iff", true);
        CHECK(t != nullptr, "open v1");
        if (t)
        {
            typedef DataTableColumnType CT;
            CHECK(t->getNumColumns() == 12 && t->getNumRows() == 3, "v1 shape");
            CHECK(t->getDataTypeForColumn(0).getType() == CT::DT_Int && t->getDataTypeForColumn(0).getBasicType() == CT::DT_Int, "i");
            CHECK(t->getDataTypeForColumn(1).getType() == CT::DT_Float, "f");
            CHECK(t->getDataTypeForColumn(2).getType() == CT::DT_String, "s");
            CHECK(t->getDataTypeForColumn(3).getType() == CT::DT_Bool && t->getDataTypeForColumn(3).getBasicType() == CT::DT_Int, "b");
            CHECK(t->getDataTypeForColumn(4).getType() == CT::DT_HashString && t->getDataTypeForColumn(4).getBasicType() == CT::DT_Int, "h");
            CHECK(t->getDataTypeForColumn(5).getType() == CT::DT_Enum && t->getDataTypeForColumn(5).getBasicType() == CT::DT_Int, "e");
            CHECK(t->getDataTypeForColumn(6).getType() == CT::DT_Enum && t->getDataTypeForColumn(6).getBasicType() == CT::DT_Int, "z");
            CHECK(t->getDataTypeForColumn(7).getType() == CT::DT_Comment && t->getDataTypeForColumn(7).getBasicType() == CT::DT_Comment, "c");
            CHECK(t->getDataTypeForColumn(8).getType() == CT::DT_Unknown && t->getDataTypeForColumn(8).getBasicType() == CT::DT_Unknown, "q (unknown)");
            CHECK(t->getDataTypeForColumn(9).getType() == CT::DT_PackedObjVars && t->getDataTypeForColumn(9).getBasicType() == CT::DT_String, "p");
            CHECK(t->getDataTypeForColumn(10).getType() == CT::DT_Int, "upper-case I accepted (tolower)");

            // data
            CHECK(t->getIntValue("i5", 1) == 9 && t->getFloatValue("f", 1) == -1.0f && t->getStringValue("s", 1) == "str", "row1 basic cells");
            CHECK(t->getIntValue("bb", 1) == 0 && t->getIntValue("hh", 1) == 1234 && t->getIntValue("ee", 1) == 40 && t->getIntValue("zz", 1) == 10, "row1 specialized cells (stored values are raw ints)");
            CHECK(t->getStringValue("pp", 1) == "n|1|v|$|" && t->getIntValue(10, 1) == 3 && t->getIntValue(11, 1) == 1, "row1 tail (no bytes for the c/q columns)");
            CHECK(t->getCell(7, 1) == nullptr && t->getCell(8, 2) == nullptr, "comment/unknown cells are null");
            CHECK(t->getCell(0, 0) == t->getCell(0, 2) && t->getCell(0, 0) == t->getDataTypeForColumn(0).getDefaultCell(), "int default sharing");
            CHECK(t->getCell(1, 0) == t->getCell(1, 2) && t->getCell(5, 0) == t->getCell(5, 2) && t->getCell(2, 0) == t->getDataTypeForColumn(2).getDefaultCell(), "float/enum/string default sharing");
            CHECK(t->getCell(3, 0) == t->getCell(3, 2), "bool default sharing");
            CHECK(t->getCell(0, 1) != t->getDataTypeForColumn(0).getDefaultCell(), "non default cell not shared");

            // defaults (mangleValue("") then atoi/atof)
            CHECK(t->getIntDefaultForColumn("i5") == 5, "i[5] default");
            CHECK(t->getFloatDefaultForColumn("f") == 0.5f, "f[0.5] default");
            CHECK(t->getStringDefaultForColumn("s").empty(), "s default");
            CHECK(t->getIntDefaultForColumn("bb") == 1 && t->getStringDefaultForColumn("bb") == "1", "b[1] default");
            CHECK(t->getIntDefaultForColumn("hh") == (int)CrcName("hello").getCrc(), "h[hello] default = CRC of the string");
            CHECK(t->getIntDefaultForColumn("ee") == 2 && t->getStringDefaultForColumn("ee") == "2", "e(...)[b] default mangles to the enum value");
            CHECK(t->getIntDefaultForColumn("zz") == 20, "z(table)[two] default looked up in the enum table");
            CHECK(t->getIntDefaultForColumn(10) == 0, "I default 0");
            CHECK(t->getDataTypeForColumn(5).getDefaultCell() != nullptr && t->getDataTypeForColumn(6).getDefaultCell() != nullptr, "enum default cells exist");
            CHECK(t->getDataTypeForColumn(0).getEnumMap() == nullptr && t->getDataTypeForColumn(5).getEnumMap() && t->getDataTypeForColumn(5).getEnumMap()->size() == 3, "enum map built");
            int ev = 0;
            CHECK(t->getDataTypeForColumn(5).lookupEnum("c", ev) && ev == 40 && !t->getDataTypeForColumn(5).lookupEnum("zzz", ev), "lookupEnum");
            const std::map<std::string, int> *zm = t->getDataTypeForColumn(6).getEnumMap();
            CHECK(zm && zm->size() == 3 && zm->at("one") == 10 && zm->at("three") == 30, "z enum keys are trimmed");
            CHECK(DataTableManager::isOpen("datatables/enum.iff"), "'z' column opened its enum table through the manager");

            // duplicate column name: the later one wins
            CHECK(t->findColumnNumber("i5") == 0, "(names differ: 'i5' unique)");
            // mangleValue behaviour
            std::string v;
            CHECK(t->getDataTypeForColumn(3).mangleValue(v) && v == "1", "bool mangle empty -> default");
            v = "2"; CHECK(!t->getDataTypeForColumn(3).mangleValue(v), "bool 2 rejected");
            v = "0"; CHECK(t->getDataTypeForColumn(3).mangleValue(v), "bool 0 accepted");
            v = "b"; CHECK(t->getDataTypeForColumn(5).mangleValue(v) && v == "2", "enum label -> number");
            v = "x"; CHECK(!t->getDataTypeForColumn(5).mangleValue(v), "unknown enum label rejected");
            v = "hello"; CHECK(t->getDataTypeForColumn(4).mangleValue(v) && std::atoi(v.c_str()) == (int)CrcName("hello").getCrc(), "hash value -> crc");
            v = "n|1|v|$|"; CHECK(t->getDataTypeForColumn(9).mangleValue(v), "packed objvar valid");
            v = "n|x|v|$|"; CHECK(!t->getDataTypeForColumn(9).mangleValue(v), "packed objvar bad int field");
            v = "n|1"; CHECK(!t->getDataTypeForColumn(9).mangleValue(v), "packed objvar truncated");
            v = "n|-1|v|$|"; CHECK(!t->getDataTypeForColumn(9).mangleValue(v), "pre-CU packed objvar int field accepts digits only");
            v = ""; CHECK(t->getDataTypeForColumn(0).mangleValue(v) && v == "5", "int mangle empty -> default");
        }
    }

    // ---- value-type specifics: required/unique, bad enum default, unknown 'z' table
    {
        std::string rows;
        le32(rows, 3);                                   // col "u": i[unique]
        prov.files["datatables/v2.iff"] = dtii("0001", {"u", "bad", "zmiss", "after"}, {"i[unique]", "e(a=1)[nope]", "z(datatables/missing.iff)[x]", "i"}, "", 0, false);
        UtilityDiag::resetRecorded();
        DataTable *t = DataTableManager::getTable("datatables/v2.iff", true);
        CHECK(t != nullptr && t->getNumRows() == 0 && t->getNumColumns() == 4, "v2 shape");
        if (t)
        {
            CHECK(t->getDataTypeForColumn(0).areUniqueCellsRequired(), "areUniqueCellsRequired");
            std::string v; CHECK(!t->getDataTypeForColumn(0).mangleValue(v) && v.empty(), "unique/required: empty value is not defaulted");
            CHECK(t->getIntDefaultForColumn(0) == 0, "unique default cell is 0");
            CHECK(t->getDataTypeForColumn(1).getBasicType() == DataTableColumnType::DT_Unknown, "enum whose default is not a member -> unknown basic type");
            bool warned = false;
            for (size_t i = 0; i < UtilityDiag::recordedWarnings().size(); ++i)
                if (UtilityDiag::recordedWarnings()[i].find("Default value [nope] is not a member of enumeration") != std::string::npos) warned = true;
            CHECK(warned, "warning 'Default value [%%s] is not a member of enumeration'");
            CHECK(t->getDataTypeForColumn(2).getBasicType() == DataTableColumnType::DT_Unknown && t->getDataTypeForColumn(2).getDefaultCell() == nullptr, "z with a missing table -> unknown, no default cell");
        }
    }
    // rows against such columns carry no bytes: 'bad' and 'zmiss' columns are skipped, 'after' is read
    {
        std::string rows;
        le32(rows, 11); le32(rows, 22);                  // u, after   (bad/zmiss: unknown -> no data)
        prov.files["datatables/v3.iff"] = dtii("0001", {"u", "bad", "zmiss", "after"}, {"i", "e(a=1)[nope]", "z(datatables/missing.iff)[x]", "i"}, rows, 1, false);
        DataTable *t = DataTableManager::getTable("datatables/v3.iff", true);
        CHECK(t && t->getIntValue("u", 0) == 11 && t->getIntValue("after", 0) == 22 && t->getCell(1, 0) == nullptr, "unknown columns consume no row bytes");
    }

    // ---- duplicate column names: later wins
    {
        std::string rows; le32(rows, 1); le32(rows, 2);
        prov.files["datatables/dup.iff"] = dtii("0001", {"x", "x"}, {"i", "i"}, rows, 1, false);
        DataTable *t = DataTableManager::getTable("datatables/dup.iff", true);
        CHECK(t && t->findColumnNumber("x") == 1 && t->getIntValue("x", 0) == 2, "later duplicate column name wins");
    }

    // ---- error paths
    {
        prov.files["datatables/badver.iff"] = form("DTII", form("0002", chunk("COLS", std::string(4, '\0'))));
        CHECK_FATAL(DataTableManager::open("datatables/badver.iff"), "unknown DataTable file format [0002]");
        CHECK(!DataTableManager::isOpen("datatables/badver.iff"), "failed load is not registered");
        std::string rows;
        prov.files["datatables/badtype.iff"] = dtii("0000", {"a"}, {"7"}, rows, 0, true);
        CHECK_FATAL(DataTableManager::open("datatables/badtype.iff"), "unknown column type loaded from version 0000");
        prov.files["datatables/notdtii.iff"] = form("XXXX", chunk("COLS", std::string(4, '\0')));
        CHECK_FATAL(DataTableManager::open("datatables/notdtii.iff"), "expected FORM DTII");
    }

    // ---- string-helper edge cases of the type-spec parser (review fixes; semantics read from the STLport arithmetic)
    {
        // getDelimStr: substr(l+1, r-l-1) with an unsigned count -> when the last ']' precedes the first '['
        // the count wraps and the rest of the string after '[' is returned (not "").
        DataTableColumnType s("s]x[abc");
        std::string v;
        CHECK(s.mangleValue(v) && v == "abc", "getDelimStr: right delimiter before left -> tail after the left one (got [%s])", v.c_str());
        // 'e' list: the value is substr(eq+1, comma-eq-1); a ',' before the '=' makes the count wrap, so the
        // value runs to the end of the list ("3," -> atoi 3), and the label keeps the comma ("x,y").
        DataTableColumnType e("e(x,y=3)[y]");
        int ev = -1;
        CHECK(e.lookupEnum("x,y", ev) && ev == 3, "enum: label before a stray ',' gets the value after '=' (got %d)", ev);
        CHECK(e.lookupEnum("y", ev) && ev == 3 && e.getBasicType() == DataTableColumnType::DT_Int, "enum: following label parsed");
        // trim: a key made only of whitespace has no first-not-of position and is returned unchanged.
        std::string rows;
        cstr(rows, "   "); le32(rows, 50);
        cstr(rows, " k "); le32(rows, 60);
        prov.files["datatables/enum_ws.iff"] = dtii("0001", {"k", "v"}, {"s", "i"}, rows, 2, false);
        DataTableColumnType z("z(datatables/enum_ws.iff)[k]");
        CHECK(z.lookupEnum("   ", ev) && ev == 50 && !z.lookupEnum("", ev), "z: all-whitespace key kept unchanged by trim");
        CHECK(z.lookupEnum("k", ev) && ev == 60, "z: padded key trimmed");
    }

    // ---- manager: cache, reload, callbacks, close
    {
        static int s_calls = 0;
        s_calls = 0;
        DataTableManager::addReloadCallback("datatables/v0.iff", [] { ++s_calls; });
        DataTable *a = DataTableManager::getTable("datatables/v0.iff", false);
        CHECK(a && DataTableManager::open("datatables/v0.iff") == a, "open() of an already open table returns the cached one");
        CHECK(s_calls == 0, "callback not run for a cached table");
        DataTable *b = DataTableManager::reload("datatables/v0.iff");
        CHECK(b != nullptr && s_calls == 1, "reload runs the callbacks registered for the name");
        CHECK(DataTableManager::reloadIfOpen("datatables/none.iff") == nullptr, "reloadIfOpen on a table that is not open -> NULL");
        CHECK(DataTableManager::reloadIfOpen("datatables/v0.iff") != nullptr && s_calls == 2, "reloadIfOpen reloads");
        DataTableManager::close("datatables/v0.iff");
        CHECK(!DataTableManager::isOpen("datatables/v0.iff") && DataTableManager::getTable("datatables/v0.iff", false) == nullptr, "close");
        DataTableManager::close("datatables/v0.iff");   // closing twice is harmless
    }

    // ---- cell pools: everything allocated is returned
    {
        MemoryBlockManager *ip = DataTableCellInt::blockManager();
        MemoryBlockManager *fp = DataTableCellFloat::blockManager();
        MemoryBlockManager *sp = DataTableCellString::blockManager();
        CHECK(ip && fp && sp, "pools installed with the manager");
        if (ip && fp && sp)
        {
            CHECK(ip->getAllocatedCount() > 0 && fp->getAllocatedCount() > 0 && sp->getAllocatedCount() > 0, "cells were pool allocated (%u/%u/%u)", (unsigned)ip->getAllocatedCount(), (unsigned)fp->getAllocatedCount(), (unsigned)sp->getAllocatedCount());
            CHECK(ip->getAllocatedCount() > 0, "live cells before remove: %u int, %u float, %u string", (unsigned)ip->getAllocatedCount(), (unsigned)fp->getAllocatedCount(), (unsigned)sp->getAllocatedCount());
            CHECK(ip->getElementSize() == 8 && std::string(ip->getName()) == "DataTableCellInt::ms_memoryBlockManager", "pool name/element size (the original passes 8)");
        }
    }
    DataTableManager::remove();
    CHECK(!DataTableManager::isInstalled(), "removed");
    CHECK(DataTableManager::liveCellCountAtLastRemove() == 0, "all cells returned to the pools at remove (live=%u)", (unsigned)DataTableManager::liveCellCountAtLastRemove());
    CHECK(DataTableCellInt::blockManager() == nullptr && DataTableCellFloat::blockManager() == nullptr && DataTableCellString::blockManager() == nullptr, "pools destroyed");
    CHECK_FATAL(DataTableManager::remove(), "not installed");
    CHECK_FATAL(DataTableManager::open("datatables/v0.iff"), "not installed");

    // ---- SetupSharedUtility: only the DataTableManager step is done, the rest is flagged
    {
        UtilityDiag::resetRecorded();
        SetupSharedUtility::install();
        CHECK(DataTableManager::isInstalled(), "SetupSharedUtility::install installs the DataTableManager");
        CHECK(UtilityDiag::recordedUnimplemented().size() >= 6, "SetupSharedUtility::install flags the unreconstructed steps (%u)", (unsigned)UtilityDiag::recordedUnimplemented().size());
        SetupSharedUtility::remove();
        CHECK(!DataTableManager::isInstalled(), "SetupSharedUtility::remove");
    }
    IffSource::setProvider(nullptr);
    UtilityDiag::setRecording(false);
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);   // UtilityDiag::fatal forwards to Fatal(): make it throw FatalException
    PerThreadData::install();                 // ExitChain (used by PersistentCrcString::install) lives in the per-thread data
    PersistentCrcString::install();           // name pools used by the CrcString based keys
    Log::setEchoToStderr(false);
    testSynthetic();
    printf("datatable_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
