// ResourceClassObject.cpp -- see ResourceClassObject.h.
#include "ResourceClassObject.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "Universe.h"

const char *const ResourceClassObject::cms_resourceTreeTableName = "datatables/resource/resource_tree.iff";

ResourceClassObject::ResourceClassObject()
    : m_resourceClassName(), m_parentClass(0), m_friendlyName(), m_minTypes(0), m_maxTypes(0), m_minPools(0), m_maxPools(0),
      m_crateTemplate(), m_nameTable(), m_recycled(false), m_permanent(false), m_recycledVersion(0), m_children(new ClassList)
{
}

ResourceClassObject::~ResourceClassObject()
{
    delete m_children;
    m_children = 0;
    m_parentClass = 0;
    m_recycledVersion = 0;
}

void ResourceClassObject::debugOutput(std::string &output, int numSpaces) const
{
    for (int i = 0; i < numSpaces; ++i)
        output += "  ";               // string
    output += m_resourceClassName;
    output += " (";
    output += m_friendlyName;
    output += ") ";
    output += "\n";
    for (ClassList::const_iterator j = m_children->begin(); j != m_children->end(); ++j)
        (*j)->debugOutput(output, numSpaces + 1);
}

void ResourceClassObject::setupUniverse()
{
    Universe::getInstance().registerResourceClassObject(*this);
    if (m_parentClass)
        m_parentClass->addChildClass(*this);
}

void ResourceClassObject::addChildClass(ResourceClassObject &child)
{
    m_children->push_back(&child);
}

const std::string &ResourceClassObject::getDefaultResourceCrate() const
{
    static const std::string nothing;
    return nothing;
}

const std::string &ResourceClassObject::getDefaultResourceNameTable() const
{
    static const std::string nothing;
    return nothing;
}

void ResourceClassObject::setAttributesFromDataTable(DataTable &, int)
{
}

bool ResourceClassObject::isDerivedFrom(const ResourceClassObject &masterClass) const
{
    for (const ResourceClassObject *c = this; c; c = c->m_parentClass)
        if (c == &masterClass)
            return true;
    return false;
}

void ResourceClassObject::getCrateTemplate(std::string &buffer) const
{
    const ResourceClassObject *c = this;
    for (;;)
    {
        if (!c->m_crateTemplate.empty())
        {
            buffer = c->m_crateTemplate;
            return;
        }
        if (!c->m_parentClass)
        {
            buffer = c->getDefaultResourceCrate();      // vtable slot 3 of the topmost class
            return;
        }
        c = c->m_parentClass;
    }
}

void ResourceClassObject::getNameTable(std::string &buffer) const
{
    const ResourceClassObject *c = this;
    for (;;)
    {
        if (!c->m_nameTable.empty())
        {
            buffer = c->m_nameTable;
            return;
        }
        if (!c->m_parentClass)
        {
            buffer = c->getDefaultResourceNameTable();  // vtable slot 4 of the topmost class
            return;
        }
        c = c->m_parentClass;
    }
}

std::string ResourceClassObject::getNameTable() const
{
    std::string buffer;
    getNameTable(buffer);
    return buffer;
}

bool ResourceClassObject::isLeaf() const
{
    return m_children->empty();
}

void ResourceClassObject::getChildren(std::vector<const ResourceClassObject *> &children, bool recurse) const
{
    if (!m_children)
        return;
    for (ClassList::const_iterator i = m_children->begin(); i != m_children->end(); ++i)
    {
        if (*i)
        {
            children.push_back(*i);
            if (recurse)
                (*i)->getChildren(children, recurse);
        }
    }
}

void ResourceClassObject::getLeafChildren(std::vector<const ResourceClassObject *> &children) const
{
    if (!m_children)
        return;
    for (ClassList::const_iterator i = m_children->begin(); i != m_children->end(); ++i)
    {
        if (*i)
        {
            if ((*i)->isLeaf())
                children.push_back(*i);
            else
                (*i)->getLeafChildren(children);
        }
    }
}

// parse the resource spreadsheet.  The sheet is human-edited: the class name is indented into one of the columns
// "CLASS 1".."CLASS 8" and the column index says what it derives from (parents[column-1]).
void ResourceClassObject::loadTreeFromIff()
{
    const std::string tableName(cms_resourceTreeTableName);
    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (table)
    {
        std::string classHeader[8];
        for (int i = 0; i < 8; ++i)
            classHeader[i] = std::string("CLASS ") + static_cast<char>('1' + i);

        static const std::string colName_resourceClassName = "ENUM";
        static const std::string colName_maxTypes = "Maximum # types";
        static const std::string colName_minTypes = "Minimum # types";
        static const std::string colName_maxPools = "Maximum # Pools";
        static const std::string colName_minPools = "Minimum # Pools";
        static const std::string colName_crateTemplate = "Resource Container Type";
        static const std::string colName_nameTable = "Random Name Class";
        static const std::string colName_index = "INDEX";
        static const std::string colName_recycled = "Recycled";
        static const std::string colName_permanent = "Permanent";

        std::map<int, ResourceClassObject *> resourceClasses;
        ResourceClassObject *parents[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        const int numRows = table->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            if (table->getIntValue(colName_index, row) <= 0)
                continue;       // rows without a positive INDEX are skipped (the original has no warning)

            ResourceClassObject *const newClass = Universe::getInstance().makeResourceClassObject();     // vtable slot 1

            for (int wheresTheName = 0; wheresTheName < 8; ++wheresTheName)
            {
                const std::string &possibleName = table->getStringValue(classHeader[wheresTheName], row);
                if (!possibleName.empty())
                {
                    newClass->m_parentClass = wheresTheName == 0 ? 0 : parents[wheresTheName - 1];
                    parents[wheresTheName] = newClass;
                    newClass->m_friendlyName = possibleName;
                    break;
                }
            }

            newClass->m_resourceClassName = table->getStringValue(colName_resourceClassName, row);
            newClass->m_maxTypes = table->getIntValue(colName_maxTypes, row);
            newClass->m_minTypes = table->getIntValue(colName_minTypes, row);
            newClass->m_maxPools = table->getIntValue(colName_maxPools, row);
            newClass->m_minPools = table->getIntValue(colName_minPools, row);
            newClass->m_crateTemplate = table->getStringValue(colName_crateTemplate, row);
            newClass->m_nameTable = table->getStringValue(colName_nameTable, row);
            newClass->m_recycled = table->getIntValue(colName_recycled, row) != 0;
            newClass->m_permanent = table->getIntValue(colName_permanent, row) != 0;

            newClass->setupUniverse();                                  // vtable slot 2
            newClass->setAttributesFromDataTable(*table, row);          // vtable slot 5
            if (newClass->m_recycled && newClass->m_parentClass)        // original: unguarded `parent->recycledVersion = this` (null parent would crash)
                newClass->m_parentClass->m_recycledVersion = newClass;

            resourceClasses[table->getIntValue(colName_index, row)] = newClass;     // used to match up fractal parameters
        }

        Universe::getInstance().resourceClassTreeLoaded(resourceClasses);           // vtable slot 0
    }

    DataTableManager::close(tableName);                                  // done even when the table was missing
}
