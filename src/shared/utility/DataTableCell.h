// DataTableCell.h -- cells of a DataTable.
//
#ifndef SWG_SHARED_UTILITY_DATATABLECELL_H
#define SWG_SHARED_UTILITY_DATATABLECELL_H

#include "MemoryBlockManager.h"   // sharedFoundation (src/shared/foundation), the reconstructed pool
#include <cstddef>
#include <string>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class DataTableCell
{
public:
    enum Kind { K_Int, K_Float, K_String };
    virtual ~DataTableCell() {}
    virtual Kind kind() const = 0;      // reconstruction addition (the original reads +4 blindly)
};

class DataTableCellInt : public DataTableCell
{
public:
    explicit DataTableCellInt(int value) : m_value(value) {}
    Kind kind() const override { return K_Int; }
    int getValue() const { return m_value; }
    static void install();
    static void remove();                                                         // freed by DataTableManager::remove
    static MemoryBlockManager *blockManager();
    static void *operator new(size_t size);
    static void operator delete(void *p);
private:
    int m_value;
};

class DataTableCellFloat : public DataTableCell
{
public:
    explicit DataTableCellFloat(float value) : m_value(value) {}
    Kind kind() const override { return K_Float; }
    float getValue() const { return m_value; }
    static void install();
    static void remove();
    static MemoryBlockManager *blockManager();
    static void *operator new(size_t size);
    static void operator delete(void *p);
private:
    float m_value;
};

class DataTableCellString : public DataTableCell
{
public:
    explicit DataTableCellString(const std::string &value) : m_value(value) {}
    Kind kind() const override { return K_String; }
    const std::string &getValue() const { return m_value; }
    static void install();
    static void remove();
    static MemoryBlockManager *blockManager();
    static void *operator new(size_t size);
    static void operator delete(void *p);
private:
    std::string m_value;
};

SWG_ORIGINAL_LAYOUT(sizeof(DataTableCellInt) == 8, "original DataTableCellInt is { vptr, int } = 8 bytes (element size 8)");
SWG_ORIGINAL_LAYOUT(sizeof(DataTableCellFloat) == 8, "original DataTableCellFloat is { vptr, float } = 8 bytes (element size 8)");

#endif
