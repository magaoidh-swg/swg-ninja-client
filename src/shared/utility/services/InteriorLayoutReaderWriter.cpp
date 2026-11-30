// InteriorLayoutReaderWriter.cpp -- see InteriorLayoutReaderWriter.h.
#include "InteriorLayoutReaderWriter.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "Tag.h"
#include "UtilityDiag.h"

namespace
{
    const Tag TAG_INLY = TAG_STR("INLY");
    const Tag TAG_NODE = TAG_STR("NODE");
    const Tag TAG_0000 = TAG_STR("0000");
}

// ---------------------------------------------------------------------------------------------------------------------
class InteriorLayoutReaderWriter::Node
{
public:
    explicit Node(const char *cellName) : m_cellName(cellName, true) {}
    ~Node() {}

    const CrcString &getCellName() const { return m_cellName; }
    int getNumberOfObjects() const { return static_cast<int>(m_objects.size()); }
    const CrcString &getObjectTemplateName(int index) const { return m_objects[static_cast<size_t>(index)].name; }
    const Transform &getTransform_o2p(int index) const { return m_objects[static_cast<size_t>(index)].transform; }

    void addObject(const char *objectTemplateName, const Transform &transform_o2p)
    {
        if (!objectTemplateName)
            UtilityDiag::fatal("");
        Entry e(objectTemplateName, transform_o2p);
        m_objects.push_back(e);
    }

private:
    struct Entry
    {
        Entry(const char *n, const Transform &t) : name(n, true), transform(t) {}
        PersistentCrcString name;      // +0 (0x10)
        Transform           transform; // +0x10 (0x30)
    };
    Node(const Node &);
    Node &operator=(const Node &);

    PersistentCrcString m_cellName;    // +0
    std::vector<Entry>  m_objects;     // +0x10
};

// ---------------------------------------------------------------------------------------------------------------------
InteriorLayoutReaderWriter::InteriorLayoutReaderWriter()
    : m_fileName(), m_nodeMap(new NodeMap()), m_numberOfObjects(0)
{
}

InteriorLayoutReaderWriter::~InteriorLayoutReaderWriter()
{
    clear();
    delete m_nodeMap;
}

bool InteriorLayoutReaderWriter::load(const char *fileName)
{
    clear();

    Iff iff;
    if (IffSource::open(fileName, iff, true))
    {
        load(iff);
        return true;
    }
    return false;
}

bool InteriorLayoutReaderWriter::save(const char *fileName) const
{
    IffWriter iff;
    save(iff);
    return iff.write(fileName, true);
}

int InteriorLayoutReaderWriter::getNumberOfCellNames() const
{
    return static_cast<int>(m_nodeMap->size());
}

const CrcString &InteriorLayoutReaderWriter::getCellName(int index) const
{
    NodeMap::const_iterator it = m_nodeMap->begin();
    for (int i = 0; i < index; ++i)
        ++it;
    return *it->first;
}

bool InteriorLayoutReaderWriter::hasCellName(const CrcString &cellName) const
{
    return m_nodeMap->find(&cellName) != m_nodeMap->end();
}

int InteriorLayoutReaderWriter::getNumberOfObjects(const CrcString &cellName) const
{
    NodeMap::const_iterator it = m_nodeMap->find(&cellName);
    if (it == m_nodeMap->end())
        return 0;
    return it->second->getNumberOfObjects();
}

// a missing cell yields the shared empty PersistentCrcString
const CrcString &InteriorLayoutReaderWriter::getObjectTemplateName(const CrcString &cellName, int index) const
{
    NodeMap::const_iterator it = m_nodeMap->find(&cellName);
    if (it == m_nodeMap->end())
        return PersistentCrcString::getEmpty();
    return it->second->getObjectTemplateName(index);
}

// a missing cell yields Transform::identity
const Transform &InteriorLayoutReaderWriter::getTransform_o2p(const CrcString &cellName, int index) const
{
    NodeMap::const_iterator it = m_nodeMap->find(&cellName);
    if (it == m_nodeMap->end())
        return Transform::identity;
    return it->second->getTransform_o2p(index);
}

int InteriorLayoutReaderWriter::getNumberOfObjects() const
{
    return m_numberOfObjects;
}

// unique (by CrcString ==) object template names, in cell order
void InteriorLayoutReaderWriter::getObjectTemplateNames(std::vector<const CrcString *> &crcStringVector)
{
    crcStringVector.reserve(crcStringVector.size() > static_cast<size_t>(m_numberOfObjects) ? crcStringVector.size() : static_cast<size_t>(m_numberOfObjects));
    for (NodeMap::const_iterator it = m_nodeMap->begin(); it != m_nodeMap->end(); ++it)
    {
        const Node *const node = it->second;
        for (int i = 0; i < node->getNumberOfObjects(); ++i)
        {
            const CrcString &name = node->getObjectTemplateName(i);
            size_t j = 0;
            for (; j < crcStringVector.size(); ++j)
                if (*crcStringVector[j] == name)
                    break;
            if (j == crcStringVector.size())
                crcStringVector.push_back(&name);
        }
    }
}

void InteriorLayoutReaderWriter::clear()
{
    for (NodeMap::iterator it = m_nodeMap->begin(); it != m_nodeMap->end(); ++it)
        delete it->second;
    m_nodeMap->clear();
    m_numberOfObjects = 0;
}

void InteriorLayoutReaderWriter::addObject(const char *cellName, const char *objectTemplateName, const Transform &transform_o2p)
{
    const TemporaryCrcString cellNameKey(cellName, true);
    Node *node = 0;
    NodeMap::iterator it = m_nodeMap->find(&cellNameKey);
    if (it != m_nodeMap->end())
    {
        node = it->second;
    }
    else
    {
        node = new Node(cellName);
        m_nodeMap->insert(std::make_pair(static_cast<const CrcString *>(&node->getCellName()), node));
    }
    node->addObject(objectTemplateName, transform_o2p);
    ++m_numberOfObjects;
}

void InteriorLayoutReaderWriter::load(Iff &iff)
{
    if (!iff.enterForm(TAG_INLY))
        return;
    const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    // other versions: the original only formats the location
    iff.exitForm();
}

void InteriorLayoutReaderWriter::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    while (iff.getNumberOfBlocksLeft() != 0)
    {
        iff.enterChunk(TAG_NODE);
        const std::string objectTemplateName = IffRead::cString(iff);   // first string
        const std::string cellName = IffRead::cString(iff);             // second string
        const Transform transform_o2p = IffRead::floatTransform(iff);
        addObject(cellName.c_str(), objectTemplateName.c_str(), transform_o2p);
        iff.exitChunk();
    }
    iff.exitForm();
}

void InteriorLayoutReaderWriter::save(IffWriter &iff) const
{
    iff.insertForm(TAG_INLY);
    iff.insertForm(TAG_0000);
    for (NodeMap::const_iterator it = m_nodeMap->begin(); it != m_nodeMap->end(); ++it)
    {
        const Node *const node = it->second;
        for (int i = 0; i < node->getNumberOfObjects(); ++i)
        {
            iff.insertChunk(TAG_NODE);
            iff.insertChunkString(node->getObjectTemplateName(i).getString());
            iff.insertChunkString(node->getCellName().getString());
            iff.insertChunkFloatTransform(node->getTransform_o2p(i));
            iff.exitChunk();
        }
    }
    iff.exitForm();
    iff.exitForm();
}
