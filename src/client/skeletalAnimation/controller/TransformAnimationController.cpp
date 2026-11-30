// TransformAnimationController.cpp -- see TransformAnimationController.h.
#include "TransformAnimationController.h"
#include "AnimationControllerHooks.h"
#include "AnimationEnvironment.h"
#include "Fatal.h"
#include "SkeletalAnimationDebugging.h"
#include <algorithm>

// ----------------------------------------------------------------------------------------------------------------------
// Bookmark / TransformBookmark
// ----------------------------------------------------------------------------------------------------------------------

TransformAnimationController::Bookmark::~Bookmark() {}
TransformAnimationController::Bookmark::Bookmark() {}

TransformAnimationController::TransformBookmark::TransformBookmark(int transformCountHint)
    : Bookmark(), m_transformDataVector(new std::vector<TransformData *>())
{
    if (transformCountHint > 0)
        m_transformDataVector->reserve(static_cast<size_t>(transformCountHint));
}

TransformAnimationController::TransformBookmark::~TransformBookmark()
{
    for (size_t i = 0; i < m_transformDataVector->size(); ++i)
        delete (*m_transformDataVector)[i];
    delete m_transformDataVector;
}

void TransformAnimationController::TransformBookmark::addTransform(const CrcLowerString &transformName, const Quaternion &rotation, const Vector &translation)
{
    m_transformDataVector->push_back(new TransformData(transformName, rotation, translation));
}

int TransformAnimationController::TransformBookmark::getTransformCount() const
{
    return static_cast<int>(m_transformDataVector->size());
}

// no range check in the release build
const CrcLowerString &TransformAnimationController::TransformBookmark::getTransformName(int index) const
{
    return (*m_transformDataVector)[static_cast<size_t>(index)]->transformName;
}

const Quaternion &TransformAnimationController::TransformBookmark::getRotation(int index) const
{
    return (*m_transformDataVector)[static_cast<size_t>(index)]->rotation;
}

const Vector &TransformAnimationController::TransformBookmark::getTranslation(int index) const
{
    return (*m_transformDataVector)[static_cast<size_t>(index)]->translation;
}

// ----------------------------------------------------------------------------------------------------------------------
// TransformAnimationController
// ----------------------------------------------------------------------------------------------------------------------

TransformAnimationController::TransformAnimationController(AnimationEnvironment &animationEnvironment, const TransformNameMap *transformNameMap)
    : m_animationEnvironment(animationEnvironment), m_transformNameMap(transformNameMap), m_nextMessageCallbackId(1), m_messageCallbackInfo(nullptr)
{
}

TransformAnimationController::~TransformAnimationController()
{
    if (m_messageCallbackInfo)
    {
        for (size_t i = 0; i < m_messageCallbackInfo->size(); ++i)
            delete (*m_messageCallbackInfo)[i];
        delete m_messageCallbackInfo;
    }
    m_transformNameMap = nullptr;
}

TransformAnimationController::Bookmark *TransformAnimationController::createBookmark() const { return nullptr; }

void TransformAnimationController::applyBookmark(const Bookmark *) {}

int TransformAnimationController::addAnimationMessageListener(AnimationMessageCallback callback, void *context)
{
    if (!m_messageCallbackInfo)
        m_messageCallbackInfo = new std::vector<MessageCallbackInfo *>();
    const int callbackId = m_nextMessageCallbackId++;
    m_messageCallbackInfo->push_back(new MessageCallbackInfo(callbackId, callback, context));
    return callbackId;
}

// the list is sorted by id: lower_bound, remove the entry when its id is <= the requested one
void TransformAnimationController::removeAnimationMessageListener(int id)
{
    if (!m_messageCallbackInfo)
        return;     // the original dereferences the null list
    std::vector<MessageCallbackInfo *> &list = *m_messageCallbackInfo;
    size_t first = 0;
    size_t count = list.size();
    while (count > 0)
    {
        const size_t half = count >> 1;
        if (list[first + half]->id < id)
        {
            first += half + 1;
            count -= half + 1;
        }
        else
            count = half;
    }
    if (first != list.size() && list[first]->id <= id)
    {
        delete list[first];
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(first));
    }
}

const StateHierarchyAnimationController *TransformAnimationController::asStateHierarchyAnimationController() const { return nullptr; }
StateHierarchyAnimationController *TransformAnimationController::asStateHierarchyAnimationController() { return nullptr; }
TrackAnimationController *TransformAnimationController::asTrackAnimationController() { return nullptr; }

bool TransformAnimationController::isObjectLevelDebuggingEnabled() const
{
    Object *const focusObject = SkeletalAnimationDebugging::getFocusObject();
    if (!focusObject)
        return true;
    SkeletalAppearance2 *const appearance = m_animationEnvironment.getSkeletalAppearance();
    if (!appearance)
        return false;
    return AnimationControllerHooks::getAppearanceOwner(*appearance) == focusObject;
}

int TransformAnimationController::getAnimationMessageCallbackCount() const
{
    return m_messageCallbackInfo ? static_cast<int>(m_messageCallbackInfo->size()) : 0;
}

void TransformAnimationController::getAnimationMessageCallbackInfo(int index, AnimationMessageCallback &callback, void *&context) const
{
    const MessageCallbackInfo *const info = (*m_messageCallbackInfo)[static_cast<size_t>(index)];
    callback = info->callback;
    context = info->context;
}
