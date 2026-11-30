// ResourceClassObject.h -- one node of the resource class tree (datatables/resource/resource_tree.iff).
//
#ifndef SWG_SHARED_GAME_RESOURCE_RESOURCECLASSOBJECT_H
#define SWG_SHARED_GAME_RESOURCE_RESOURCECLASSOBJECT_H

#include <map>
#include <string>
#include <vector>

class DataTable;

class ResourceClassObject
{
public:
    typedef std::vector<ResourceClassObject *> ClassList;

    ResourceClassObject();
    virtual ~ResourceClassObject();

    virtual void debugOutput(std::string &output, int numSpaces) const;
    virtual void setupUniverse();
    virtual const std::string &getDefaultResourceCrate() const;
    virtual const std::string &getDefaultResourceNameTable() const;
    virtual void setAttributesFromDataTable(DataTable &table, int row);     // slot 5 (no-op)

    // name of the data table loaded by loadTreeFromIff (string)
    static const char *const cms_resourceTreeTableName;
    static void loadTreeFromIff();

    const std::string &getResourceClassName() const { return m_resourceClassName; }
    const std::string &getFriendlyName() const { return m_friendlyName; }
    ResourceClassObject *getParent() const { return m_parentClass; }
    int getMinTypes() const { return m_minTypes; }
    int getMaxTypes() const { return m_maxTypes; }
    int getMinPools() const { return m_minPools; }
    int getMaxPools() const { return m_maxPools; }
    bool isRecycled() const { return m_recycled; }
    bool isPermanent() const { return m_permanent; }
    ResourceClassObject *getRecycledVersion() const { return m_recycledVersion; }
    const ClassList &getChildClasses() const { return *m_children; }
    bool isRoot() const { return m_parentClass == 0; }

    bool isDerivedFrom(const ResourceClassObject &masterClass) const;
    void getCrateTemplate(std::string &buffer) const;
    void getNameTable(std::string &buffer) const;
    std::string getNameTable() const;
    bool isLeaf() const;
    void getChildren(std::vector<const ResourceClassObject *> &children, bool recurse) const;
    void getLeafChildren(std::vector<const ResourceClassObject *> &children) const;

    void addChildClass(ResourceClassObject &child);

private:
    std::string m_resourceClassName;                                        // +0x04
    ResourceClassObject *m_parentClass;                                     // +0x10
    std::string m_friendlyName;                                             // +0x14
    int m_minTypes;                                                         // +0x20
    int m_maxTypes;                                                         // +0x24
    int m_minPools;                                                         // +0x28
    int m_maxPools;                                                         // +0x2c
    std::string m_crateTemplate;                                            // +0x30
    std::string m_nameTable;                                                // +0x3c
    bool m_recycled;                                                        // +0x48
    bool m_permanent;                                                       // +0x49
    ResourceClassObject *m_recycledVersion;                                 // +0x4c
    ClassList *m_children;                                                  // +0x50

    ResourceClassObject(const ResourceClassObject &);
    ResourceClassObject &operator=(const ResourceClassObject &);
};

#endif
