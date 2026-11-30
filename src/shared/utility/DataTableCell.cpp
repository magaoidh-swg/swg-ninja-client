// DataTableCell.cpp -- see DataTableCell.h.
#include "DataTableCell.h"
#include "UtilityDiag.h"

namespace
{
    MemoryBlockManager *s_intPool = nullptr;
    MemoryBlockManager *s_floatPool = nullptr;
    MemoryBlockManager *s_stringPool = nullptr;

    void *poolAlloc(MemoryBlockManager *pool, size_t size, const char *what)
    {
        if (!pool)
            UtilityDiag::fatal("%s::operator new: memory block manager not installed", what);
        if (size > (size_t)pool->getElementSize())
            UtilityDiag::fatal("%s::operator new: size %u exceeds pool element size %u", what, (unsigned)size, (unsigned)pool->getElementSize());
        void *p = pool->allocate(false);
        if (!p)
            UtilityDiag::fatal("%s::operator new: memory block manager is full", what);
        return p;
    }
}

void DataTableCellInt::install()
{
    if (!s_intPool) s_intPool = new MemoryBlockManager("DataTableCellInt::ms_memoryBlockManager", true, (int)sizeof(DataTableCellInt), 0, 0, 0);
}
void DataTableCellInt::remove()
{
    delete s_intPool;
    s_intPool = nullptr;
}
MemoryBlockManager *DataTableCellInt::blockManager() { return s_intPool; }
void *DataTableCellInt::operator new(size_t size) { return poolAlloc(s_intPool, size, "DataTableCellInt"); }
void DataTableCellInt::operator delete(void *p) { if (p && s_intPool) s_intPool->free(p); }

void DataTableCellFloat::install()
{
    if (!s_floatPool) s_floatPool = new MemoryBlockManager("DataTableCellFloat::ms_memoryBlockManager", true, (int)sizeof(DataTableCellFloat), 0, 0, 0);
}
void DataTableCellFloat::remove()
{
    delete s_floatPool;
    s_floatPool = nullptr;
}
MemoryBlockManager *DataTableCellFloat::blockManager() { return s_floatPool; }
void *DataTableCellFloat::operator new(size_t size) { return poolAlloc(s_floatPool, size, "DataTableCellFloat"); }
void DataTableCellFloat::operator delete(void *p) { if (p && s_floatPool) s_floatPool->free(p); }

void DataTableCellString::install()
{
    if (!s_stringPool) s_stringPool = new MemoryBlockManager("DataTableCellString::ms_memoryBlockManager", true, (int)sizeof(DataTableCellString), 0, 0, 0);
}
void DataTableCellString::remove()
{
    delete s_stringPool;
    s_stringPool = nullptr;
}
MemoryBlockManager *DataTableCellString::blockManager() { return s_stringPool; }
void *DataTableCellString::operator new(size_t size) { return poolAlloc(s_stringPool, size, "DataTableCellString"); }
void DataTableCellString::operator delete(void *p) { if (p && s_stringPool) s_stringPool->free(p); }
