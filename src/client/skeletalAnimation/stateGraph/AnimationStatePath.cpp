// AnimationStatePath.cpp -- see AnimationStatePath.h.
#include "AnimationStatePath.h"
#include "AnimationStateNameIdManager.h"
#include "Log.h"
#include "StateGraphCommon.h"

#include <algorithm>

// number of leading entries both paths share
int AnimationStatePath::getCommonPathLength(const AnimationStatePath &path1, const AnimationStatePath &path2)
{
    const size_t compareLength = std::min(path1.m_path.size(), path2.m_path.size());
    int commonLength = 0;
    for (size_t i = 0; i < compareLength; ++i)
    {
        if (path1.m_path[i] != path2.m_path[i])
            return commonLength;
        ++commonLength;
    }
    return commonLength;
}

void AnimationStatePath::clearPath() { m_path.clear(); }

void AnimationStatePath::appendState(const AnimationStateNameId &stateNameId) { m_path.push_back(stateNameId); }

void AnimationStatePath::removeLastState()
{
    if (m_path.empty())
        Warning("removeLastState() called on AnimationStatePath of zero length.");
    else
        m_path.pop_back();
}

bool AnimationStatePath::hasState(const AnimationStateNameId &stateNameId) const
{
    for (size_t i = 0; i < m_path.size(); ++i)
        if (m_path[i] == stateNameId)
            return true;
    return false;
}

int AnimationStatePath::getPathLength() const { return static_cast<int>(m_path.size()); }

const AnimationStateNameId &AnimationStatePath::getState(int index) const
{
    if (index < 0 || index >= getPathLength())
        StateGraph::dataFatal("AnimationStatePath::getState(%d): out of range [0, %d)", index, getPathLength());
    return m_path[static_cast<size_t>(index)];
}

void AnimationStatePath::copyTo(AnimationStatePath &destinationPath) const
{
    if (this != &destinationPath)
        destinationPath.m_path = m_path;
}

bool AnimationStatePath::operator==(const AnimationStatePath &rhs) const { return m_path == rhs.m_path; }

// equal when this path has exactly rhsLength entries and they match the first rhsLength entries of rhs
bool AnimationStatePath::isEqualTo(const AnimationStatePath &rhs, int rhsLength) const
{
    const size_t lhsSize = m_path.size();
    if (static_cast<int>(lhsSize) != rhsLength)
        return false;
    for (size_t i = 0; i < lhsSize; ++i)
        if (m_path[i] != rhs.m_path[i])
            return false;
    return true;
}

std::string AnimationStatePath::getPathString() const { return getPathString(static_cast<int>(m_path.size())); }

// The names are joined with '.'.  The length is clamped with an UNSIGNED comparison
// (cmp size, partialPathLength / jb), so a negative partialPathLength selects the whole path.
std::string AnimationStatePath::getPathString(int partialPathLength) const
{
    std::string pathString;
    const size_t count = std::min(static_cast<size_t>(static_cast<unsigned>(partialPathLength)), m_path.size());
    for (size_t i = 0; i < count; ++i)
    {
        if (i)
            pathString += '.';
        pathString += AnimationStateNameIdManager::getNameString(m_path[i]).getString();
    }
    return pathString;
}
