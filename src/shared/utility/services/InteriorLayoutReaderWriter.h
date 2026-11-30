// InteriorLayoutReaderWriter.h -- per-building interior object layout (".lay", FORM INLY / FORM 0000 / NODE chunks).
#ifndef SWG_UTILITY_SERVICES_INTERIORLAYOUTREADERWRITER_H
#define SWG_UTILITY_SERVICES_INTERIORLAYOUTREADERWRITER_H

#include "CrcStrings.h"
#include "Transform.h"
#include <map>
#include <memory>
#include <vector>

class Iff;
class IffWriter;

class InteriorLayoutReaderWriter
{
public:
    InteriorLayoutReaderWriter();
    ~InteriorLayoutReaderWriter();

    bool load(const char *fileName);
    bool save(const char *fileName) const;

    int getNumberOfCellNames() const;
    const CrcString &getCellName(int index) const;
    bool hasCellName(const CrcString &cellName) const;
    int getNumberOfObjects(const CrcString &cellName) const;
    const CrcString &getObjectTemplateName(const CrcString &cellName, int index) const;
    const Transform &getTransform_o2p(const CrcString &cellName, int index) const;

    int getNumberOfObjects() const;
    void getObjectTemplateNames(std::vector<const CrcString *> &crcStringVector);

    void clear();
    void addObject(const char *cellName, const char *objectTemplateName, const Transform &transform_o2p);

private:
    class Node;
    struct CrcPointerLess { bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; } };
    typedef std::map<const CrcString *, Node *, CrcPointerLess> NodeMap;

    void load(Iff &iff);
    void load_0000(Iff &iff);
    void save(IffWriter &iff) const;

    InteriorLayoutReaderWriter(const InteriorLayoutReaderWriter &);
    InteriorLayoutReaderWriter &operator=(const InteriorLayoutReaderWriter &);

    PersistentCrcString m_fileName;      // +0
    NodeMap            *m_nodeMap;       // +0x10
    int                 m_numberOfObjects;   // +0x14
};

#endif
