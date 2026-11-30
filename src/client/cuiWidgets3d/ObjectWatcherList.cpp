// ObjectWatcherList.cpp -- see ObjectWatcherList.h.
#include "ObjectWatcherList.h"

#include "Appearance.h"
#include "AlterResult.h"
#include "Object.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/Texture.h"
#include "Colors.h"

namespace
{
    void setRegionOfInfluenceEnabledRecursive(Object *object, bool enabled)
    {
        object->setRegionOfInfluenceEnabled(enabled);          // vtable +0x1c
        for (int i = 0; i < object->getNumberOfChildObjects(); ++i)
            setRegionOfInfluenceEnabledRecursive(object->getChildObject(i), enabled);
    }
}

ObjectWatcherList::ObjectWatcherList(int initialVectorSize) : m_altering(false)
{
    m_objects.reserve(static_cast<size_t>(initialVectorSize));
    m_alterSafe.reserve(static_cast<size_t>(initialVectorSize));
}

ObjectWatcherList::~ObjectWatcherList()
{
}

void ObjectWatcherList::addObject(Object *object)
{
    m_objects.push_back(Watcher<Object>(object));
}

bool ObjectWatcherList::find(const Object *object, int *index) const
{
    for (size_t i = 0; i < m_objects.size(); ++i)
        if (m_objects[i].getPointer() == object)
        {
            if (index)
                *index = static_cast<int>(i);
            return true;
        }
    return false;
}

void ObjectWatcherList::removeObject(const Object *object)
{
    int index = 0;
    if (find(object, &index))
        removeObjectByIndex(object, index);
}

void ObjectWatcherList::removeObjectByIndex(const Object *object, int index)
{
    m_objects[static_cast<size_t>(index)] = m_objects.back().getPointer();    // the last entry takes the slot
    m_objects.pop_back();
    for (size_t i = 0; i < m_alterSafe.size(); ++i)
        if (m_alterSafe[i].getPointer() == object)
        {
            m_alterSafe[i] = static_cast<Object *>(nullptr);                    // the alter-safe copy forgets the object
            return;
        }
}

void ObjectWatcherList::removeAll(bool deleteObjects)
{
    if (deleteObjects)
        for (size_t i = 0; i < m_objects.size(); ++i)
            if (m_objects[i].getPointer())
                delete m_objects[i].getPointer();       // the deleting destructor (vtable slot 0, argument 1); the watcher of the entry clears itself
    m_objects.clear();
}

int ObjectWatcherList::removeDeadObjects()
{
    int removed = 0;
    size_t i = 0;
    while (i < m_objects.size())
    {
        if (m_objects[i].getPointer())
            ++i;
        else
        {
            ++removed;
            for (size_t j = i + 1; j < m_objects.size(); ++j)     // the later entries move down
                m_objects[j - 1] = m_objects[j].getPointer();
            m_objects.pop_back();
        }
    }
    return removed;
}

void ObjectWatcherList::prepareToAlter()
{
    m_altering = true;
    if (&m_objects != &m_alterSafe)
        m_alterSafe = m_objects;
}

void ObjectWatcherList::alter(float time)
{
    for (size_t i = 0; i < m_alterSafe.size(); ++i)
    {
        Object *const object = m_alterSafe[i].getPointer();
        if (object && object->isInitialized() && object->alter(time) == AlterResult::cms_kill)
        {
            if (m_alterSafe[i].getPointer())
                removeObject(object);
            delete object;
        }
    }
    m_alterSafe.clear();
    m_altering = false;
}

void ObjectWatcherList::conclude()
{
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
        Object *const object = m_objects[i].getPointer();
        if (object && object->isInitialized())
            object->conclude();                         // vtable +0x14
    }
}

void ObjectWatcherList::setRegionOfInfluenceEnabled(bool enabled) const
{
    for (size_t i = 0; i < m_objects.size(); ++i)
        if (m_objects[i].getPointer())
            setRegionOfInfluenceEnabledRecursive(m_objects[i].getPointer(), enabled);
}

void ObjectWatcherList::render(const Object *excludedObject) const
{
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
        Object *const object = m_objects[i].getPointer();
        if (object && object != excludedObject)
        {
            const Appearance *const appearance = object->getAppearance();
            if (appearance)
            {
                appearance->setTransform_w(object->getTransform_o2w());
                appearance->objectListCameraRender();                         // vtable +0x60
            }
        }
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------ the camera

ObjectWatcherListCamera::ObjectWatcherListCamera() : Camera(), m_texture(nullptr)
{
}

ObjectWatcherListCamera::~ObjectWatcherListCamera()
{
    if (m_texture)
    {
        m_texture->release();
        m_texture = nullptr;
    }
}

void ObjectWatcherListCamera::addObjectList(ObjectWatcherList *list)
{
    m_objectLists.push_back(list);
}

void ObjectWatcherListCamera::removeObjectList(ObjectWatcherList *list)
{
    for (std::vector<ObjectWatcherList *>::iterator it = m_objectLists.begin(); it != m_objectLists.end();)
        if (*it == list)
            it = m_objectLists.erase(it);
        else
            ++it;
}

void ObjectWatcherListCamera::setViewObject(const Object *viewObject)
{
    m_viewObject = viewObject;
}

void ObjectWatcherListCamera::setTexture(Texture *texture)
{
    if (texture)
        texture->fetch();
    if (m_texture)
        m_texture->release();
    m_texture = texture;
}

void ObjectWatcherListCamera::beginScene() const
{
    Camera::beginScene();
    ShaderPrimitiveSorter::pushCell(m_texture, false, 0.0f, PackedArgb(0u));
}

void ObjectWatcherListCamera::drawScene() const
{
    for (size_t i = 0; i < m_objectLists.size(); ++i)
        m_objectLists[i]->setRegionOfInfluenceEnabled(true);
    for (size_t i = 0; i < m_objectLists.size(); ++i)
        m_objectLists[i]->render(m_viewObject.getPointer());
    for (size_t i = 0; i < m_objectLists.size(); ++i)
        m_objectLists[i]->setRegionOfInfluenceEnabled(false);
}

void ObjectWatcherListCamera::endScene() const
{
    ShaderPrimitiveSorter::popCell();
    Camera::endScene();
}
