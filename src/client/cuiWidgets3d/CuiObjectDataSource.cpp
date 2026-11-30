// CuiObjectDataSource.cpp -- see CuiObjectDataSource.h.
#include "CuiObjectDataSource.h"

#include "AppearanceTemplateList.h"
#include "CuiWidget3dCommon.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "UIBaseObject.h"

#include <algorithm>
#include <list>

namespace
{
    // the static UILowerStrings at (initialisers)
    const UILowerString s_objectTemplate("ObjectTemplate");
    const UILowerString s_appearanceTemplate("AppearanceTemplate");
    const UILowerString s_objectId("ObjectId");
    const UILowerString s_position("Position");
    const UILowerString s_yaw("Yaw");
    const UILowerString s_pitch("Pitch");

    // The object a UIData child describes, null (with a Warning) when the named template / object does not exist.  `owns` is true for objects created here.
    Object *createObject(UIBaseObject &data, bool &owns)
    {
        std::string name;
        owns = true;
        if (data.GetPropertyNarrow(s_objectId, name))
        {
            owns = false;
            Object *const object = NetworkIdManager::getObjectById(NetworkId(name));
            if (!object)
                Warning("CuiObjectDataSource object %s does not exist", name.c_str());
            return object;
        }
        if (data.GetPropertyNarrow(s_objectTemplate, name))
        {
            Object *const object = ObjectTemplate::createObject(name.c_str());
            if (!object)
                Warning("CuiObjectDataSource object template %s does not exist", name.c_str());
            return object;
        }
        if (data.GetPropertyNarrow(s_appearanceTemplate, name))
        {
            Appearance *const appearance = AppearanceTemplateList::createAppearance(name.c_str());
            if (!appearance)
            {
                Warning("CuiObjectDataSource appearance template %s does not exist", name.c_str());
                return nullptr;
            }
            Object *const object = new Object();
            object->setAppearance(appearance);
            return object;
        }
        return nullptr;
    }
}

CuiObjectDataSource::CuiObjectDataSource() : m_dataSource(nullptr)
{
}

CuiObjectDataSource::~CuiObjectDataSource()
{
    setDataSource(nullptr, nullptr);
}

void CuiObjectDataSource::setDataSource(UIBaseObject *dataSource, Callback *callback)
{
    if (m_dataSource == dataSource)
        return;
    if (dataSource)
        dataSource->Attach(nullptr);          // vtable +0x10
    if (m_dataSource)
        m_dataSource->Detach(nullptr);        // vtable +0x14
    m_dataSource = dataSource;
    load(callback);
}

void CuiObjectDataSource::clearObjects(Callback *callback)
{
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
        Object *const object = m_objects[i].object.getPointer();
        if (!object)
            continue;
        if (callback)
            callback->onObjectRemoved(object);
        if (m_objects[i].owns)
            delete object;                    // the deleting destructor (vtable slot 0)
    }
    m_objects.clear();
}

void CuiObjectDataSource::notifyAdded(Callback *callback)
{
    for (size_t i = 0; i < m_objects.size(); ++i)
        if (m_objects[i].object.getPointer() && callback)
            callback->onObjectAdded(m_objects[i].object.getPointer());
}

void CuiObjectDataSource::load(Callback *callback)
{
    if (!m_objects.empty())
        clearObjects(callback);
    if (!m_dataSource)
        return;

    std::list<UIBaseObject *> children;
    m_dataSource->GetChildren(children);
    for (std::list<UIBaseObject *>::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject &data = **it;
        Entry entry;
        bool owns = false;
        Object *const object = createObject(data, owns);
        if (object)
        {
            entry.object = object;
            entry.owns = owns;

            UIString positionText;
            if (data.GetProperty(s_position, positionText))
            {
                float p[3] = { 0.0f, 0.0f, 0.0f };
                if (!CuiWidget3d::parseVector(positionText, p))
                    Warning("CuiObjectDataSource position [%s] invalid", UIUnicode::wideToNarrow(positionText).c_str());
                else
                {
                    Vector position(p[0], p[1], p[2]);
                    if (object->getAttachedTo())
                        position = object->getAttachedTo()->getTransform_o2w().rotateTranslate_p2l(position);
                    object->setPosition_p(position);
                }
            }
            float yaw = 0.0f;
            if (data.GetPropertyFloat(s_yaw, yaw) && yaw != 0.0f)
                object->yaw_o(yaw);                                                                           // counter + virtual rotationChanged
            float pitch = 0.0f;
            if (data.GetPropertyFloat(s_pitch, pitch) && pitch != 0.0f)
                object->pitch_o(pitch);
        }
        m_objects.push_back(entry);
    }
    if (!m_objects.empty())
        notifyAdded(callback);
}
