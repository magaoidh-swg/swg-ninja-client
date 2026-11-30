// UIBoundary.h -- the abstract hit-test region a widget can carry in addition to its rectangle (a widget answers a hit only when one of its boundaries does).
#ifndef SWG_CLIENT_UI_UIBOUNDARY_H
#define SWG_CLIENT_UI_UIBOUNDARY_H

#include "UITypes.h"

#include <string>

class UIBoundary
{
public:
    explicit UIBoundary(const std::string &name);
    virtual bool hitTest(const UIPoint &pt) const = 0;                             // [0]
    virtual void onSizeChange(const UISize &prevSize, const UISize &curSize) = 0;  // [1]
    virtual ~UIBoundary();

    const std::string &getName() const { return m_name; }
    const std::string &getLowerName() const { return m_lowerName; }

private:
    UIBoundary(const UIBoundary &);
    UIBoundary &operator=(const UIBoundary &);

    std::string m_name;
    std::string m_lowerName;
};

#endif
