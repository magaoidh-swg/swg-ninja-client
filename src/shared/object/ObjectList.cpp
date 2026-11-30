// ObjectList.cpp -- see ObjectList.h.
#include "ObjectList.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "Fatal.h"
#include "Object.h"

namespace
{
    void setRegionOfInfluenceEnabledRecursive(const Object *object, bool enabled)
    {
        object->setRegionOfInfluenceEnabled(enabled);
        for (int i = 0; i < object->getNumberOfChildObjects(); ++i)
            setRegionOfInfluenceEnabledRecursive(object->getChildObject(i), enabled);
    }
}

ObjectList::ObjectList(int initialVectorSize)
    : m_altering(false), m_objectVector(new ObjectVector), m_alterSafeObjectVector(new ObjectVector)
{
    m_objectVector->reserve(static_cast<size_t>(initialVectorSize));
    m_alterSafeObjectVector->reserve(static_cast<size_t>(initialVectorSize));
}

ObjectList::~ObjectList()
{
    delete m_objectVector;
    delete m_alterSafeObjectVector;
}

void ObjectList::addObject(Object *objectToAdd) { m_objectVector->push_back(objectToAdd); }

void ObjectList::removeObject(const Object *objectToRemove)
{
    int index = 0;
    if (find(objectToRemove, &index))
        removeObjectByIndex(objectToRemove, index);
}

// no shifting - the last entry fills the hole; the object is NULLed in the alter-safe copy so that an ongoing alter skips it
void ObjectList::removeObjectByIndex(const Object *object, int index)
{
    (*m_objectVector)[static_cast<size_t>(index)] = m_objectVector->back();
    m_objectVector->pop_back();

    const size_t size = m_alterSafeObjectVector->size();
    for (size_t i = 0; i < size; ++i)
    {
        if ((*m_alterSafeObjectVector)[i] == object)
        {
            (*m_alterSafeObjectVector)[i] = nullptr;
            return;
        }
    }
}

void ObjectList::removeAll(bool deleteObjects)
{
    if (deleteObjects)
    {
        for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
            delete *i;
    }
    m_objectVector->clear();
}

void ObjectList::addToWorld()
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
        (*i)->addToWorld();
}

void ObjectList::removeFromWorld()
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
        (*i)->removeFromWorld();
}

// objects may be added to / removed from the list during alter without disturbing this frame's snapshot
void ObjectList::prepareToAlter()
{
    m_altering = true;
    if (m_objectVector != m_alterSafeObjectVector)
        *m_alterSafeObjectVector = *m_objectVector;
}

float ObjectList::alter(float time)
{
    float finalAlterResult = AlterResult::cms_keepNoAlter;
    for (size_t i = 0; i < m_alterSafeObjectVector->size(); ++i)
    {
        Object *const obj = (*m_alterSafeObjectVector)[i];
        if (obj && obj->isInitialized())
        {
            const float alterResult = obj->alter(time);
            if (alterResult == AlterResult::cms_kill)
            {
                // the object may already have been removed from the list during its own alter
                if ((*m_alterSafeObjectVector)[i] != nullptr)
                    removeObject(obj);
                delete obj;
            }
            else
                AlterResult::incorporateAlterResult(finalAlterResult, alterResult);
        }
    }
    m_alterSafeObjectVector->clear();
    m_altering = false;
    return finalAlterResult;
}

void ObjectList::conclude()
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
        (*i)->conclude();
}

void ObjectList::setRegionOfInfluenceEnabled(bool enabled) const
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
        setRegionOfInfluenceEnabledRecursive(*i, enabled);
}

void ObjectList::render(const Object *excludedObject) const
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
    {
        Object *const object = *i;
        if (object && object != excludedObject)
        {
            const Appearance *const appearance = object->getAppearance();
            if (appearance)
            {
                appearance->setTransform_w(object->getTransform_o2w());
                appearance->objectListCameraRender();
            }
        }
    }
}

bool ObjectList::find(const Object *objectToCheck, int *index) const
{
    for (ObjectVector::iterator i = m_objectVector->begin(); i != m_objectVector->end(); ++i)
    {
        if (*i == objectToCheck)
        {
            if (index)
                *index = static_cast<int>(i - m_objectVector->begin());
            return true;
        }
    }
    return false;
}

bool ObjectList::isEmpty() const { return m_objectVector->empty(); }
int ObjectList::getNumberOfObjects() const { return static_cast<int>(m_objectVector->size()); }
Object *ObjectList::operator[](int index) { return (*m_objectVector)[static_cast<size_t>(index)]; }
const Object *ObjectList::operator[](int index) const { return (*m_objectVector)[static_cast<size_t>(index)]; }
Object *ObjectList::getObject(int index) { return (*m_objectVector)[static_cast<size_t>(index)]; }
const Object *ObjectList::getObject(int index) const { return (*m_objectVector)[static_cast<size_t>(index)]; }
