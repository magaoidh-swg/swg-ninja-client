// UIBoundary.cpp -- see UIBoundary.h.
#include "UIBoundary.h"

#include <cctype>

namespace
{
    // Unicode::toLower of a narrow string
    std::string lowered(const std::string &s)
    {
        std::string r(s);
        for (size_t i = 0; i < r.size(); ++i)
            r[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[i])));
        return r;
    }
}

UIBoundary::UIBoundary(const std::string &name) : m_name(name), m_lowerName(lowered(name)) {}

UIBoundary::~UIBoundary() {}
