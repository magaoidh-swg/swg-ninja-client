// ObjectListCamera.cpp -- see ObjectListCamera.h.
#include "ObjectListCamera.h"

#include "Colors.h"
#include "Object.h"
#include "ObjectList.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/Texture.h"

#include <cstring>

ObjectListCamera::ObjectListCamera(int maximumNumberOfObjectLists)
: Camera(),
  m_padding1f4(0),
  m_maximumNumberOfObjectLists(maximumNumberOfObjectLists),
  m_numberOfObjectLists(0),
  m_objectLists(new const ObjectList *[static_cast<size_t>(maximumNumberOfObjectLists)]),
  m_viewObject(),
  m_texture(nullptr)
{
    std::memset(m_objectLists, 0, static_cast<size_t>(maximumNumberOfObjectLists) * sizeof(const ObjectList *));
}

ObjectListCamera::~ObjectListCamera()
{
    if (m_texture)
        m_texture->release();
    delete[] m_objectLists;
}

// no capacity check (the original stores past the end when more lists are added than the camera was created for)
void ObjectListCamera::addObjectList(const ObjectList *objectList)
{
    m_objectLists[m_numberOfObjectLists] = objectList;
    ++m_numberOfObjectLists;
}

// the last list takes the place of the removed one
void ObjectListCamera::removeObjectList(const ObjectList *objectList)
{
    int i = 0;
    for (; i < m_numberOfObjectLists; ++i)
        if (m_objectLists[i] == objectList)
            break;
    if (i < m_numberOfObjectLists)
    {
        --m_numberOfObjectLists;
        m_objectLists[i] = m_objectLists[m_numberOfObjectLists];
        m_objectLists[m_numberOfObjectLists] = nullptr;
    }
}

void ObjectListCamera::setTexture(Texture *texture)
{
    if (texture)
        texture->fetch();
    if (m_texture)
        m_texture->release();
    m_texture = texture;
}

void ObjectListCamera::setViewObject(Object *viewObject) { m_viewObject = viewObject; }

// the camera becomes current, a cell with the camera's texture as environment (no fog) is pushed
void ObjectListCamera::beginScene() const
{
    Camera::beginScene();
    ShaderPrimitiveSorter::pushCell(m_texture, false, 0.0f, PackedArgb(0u));
}

// the regions of influence are enabled while the lists render
void ObjectListCamera::drawScene() const
{
    for (int i = 0; i < m_numberOfObjectLists; ++i)
        m_objectLists[i]->setRegionOfInfluenceEnabled(true);
    for (int i = 0; i < m_numberOfObjectLists; ++i)
        m_objectLists[i]->render(m_viewObject.getPointer());
    for (int i = 0; i < m_numberOfObjectLists; ++i)
        m_objectLists[i]->setRegionOfInfluenceEnabled(false);
}

void ObjectListCamera::endScene() const
{
    ShaderPrimitiveSorter::popCell();
    Camera::endScene();
}
