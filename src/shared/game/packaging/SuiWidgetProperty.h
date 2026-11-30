// SuiWidgetProperty.h -- a (widget name, property name) pair of a SUI event subscription.
//
#ifndef SWG_SHARED_GAME_PACKAGING_SUIWIDGETPROPERTY_H
#define SWG_SHARED_GAME_PACKAGING_SUIWIDGETPROPERTY_H

#include <string>

class SuiWidgetProperty
{
public:
    SuiWidgetProperty() : widgetName(), propertyName() {}
    SuiWidgetProperty(const std::string &_widgetName, const std::string &_propertyName) : widgetName(_widgetName), propertyName(_propertyName) {}

    std::string widgetName;
    std::string propertyName;
};

#endif
