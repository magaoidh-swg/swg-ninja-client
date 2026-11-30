// UIMenuSetup.cpp -- see UIMenuSetup.h.
#include "UIMenuSetup.h"

#include "UIDataLoaders.h"
#include "UIDropdownbox.h"
#include "UIComboBox.h"
#include "UIDropdownboxStyle.h"
#include "UIGrid.h"
#include "UIListbox.h"
#include "UIListboxStyle.h"
#include "UIScrollbar.h"
#include "UITemplate.h"
#include "UILoader.h"
#include "UILoaderSetup.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIRadialMenu.h"
#include "UIRadialMenuStyle.h"
#include "UITabSet.h"
#include "UITabSetStyle.h"
#include "UITabbedPane.h"
#include "UITabbedPaneStyle.h"
#include "UITooltipStyle.h"
#include "UIManager.h"
#include "UITable.h"

#include <cstring>

namespace
{
    template <class T> struct Factory
    {
        static const UIStandardLoader<T> loader;
    };
    template <class T> const UIStandardLoader<T> Factory<T>::loader;

    bool alreadyRegistered(const char *tag)
    {
        const std::vector<std::pair<const char *, const UILoaderExtension *> > &all = UILoaderSetup::registeredExtensions();
        for (size_t i = 0; i < all.size(); ++i)
            if (std::strcmp(all[i].first, tag) == 0)
                return true;
        return false;
    }

    template <class T> void add()
    {
        if (!alreadyRegistered(T::TypeName))
            UILoaderSetup::registerExtension(T::TypeName, &Factory<T>::loader);
    }
}

namespace
{
    // the scroll bar's call into UITabbedPane::GetScrollSizes (the tab strip scrolls by tab); the menu library links the data library, so it registers the hook
    void tabbedPaneScrollSizes(UIWidget &tabbedPane, UISize &pageSize, UISize &lineSize, bool forward, bool backward)
    {
        static_cast<UITabbedPane &>(tabbedPane).GetScrollSizes(pageSize, lineSize, forward, backward);
    }

    // the tooltip drawing of UIManager::Render: UITooltipStyle::Measure and Render
    // - the text overloads when there is a text - and UITable's per-cell local tooltip
    UISize measureTooltip(const UIBaseObject &style, const UIString &text)
    {
        const UITooltipStyle *const tooltipStyle = dynamic_cast<const UITooltipStyle *>(&style);
        if (!tooltipStyle)
            return UISize(0, 0);
        return text.empty() ? tooltipStyle->Measure() : tooltipStyle->Measure(text);
    }
    void renderTooltip(const UIBaseObject &style, UICanvas &canvas, const UIString &text, UITime time)
    {
        const UITooltipStyle *const tooltipStyle = dynamic_cast<const UITooltipStyle *>(&style);
        if (!tooltipStyle)
            return;
        if (text.empty())
            tooltipStyle->Render(canvas, time);
        else
            tooltipStyle->Render(canvas, text, time);
    }
    bool tableLocalTooltip(const UIWidget &widget, const UIPoint &point, UIString &text)
    {
        const UITable *const table = dynamic_cast<const UITable *>(&widget);
        if (!table)
            return false;
        text = table->GetLocalTooltip(point);
        return true;
    }
}

namespace
{
    // UILoader::LoadFromString hands the tokens of a <Template> container to the template (UITemplate::AddToken)
    void storeTemplateToken(UIBaseObject &templateObject, const UILoaderToken &token) { static_cast<UITemplate &>(templateObject).AddToken(token); }
}

// the tags of UILoaderSetup::performSetup
void UIMenuSetup::install()
{
    UILoader::SetTemplateTokenHook(&storeTemplateToken);
    UIScrollbar::SetTabbedPaneScrollSizesHook(&tabbedPaneScrollSizes);
    UIManager::TooltipHooks tooltips;
    tooltips.measure = &measureTooltip;
    tooltips.render = &renderTooltip;
    tooltips.localTooltipAt = &tableLocalTooltip;
    UIManager::SetTooltipHooks(tooltips);
    add<UITemplate>();
    add<UIListboxStyle>();
    add<UIListbox>();
    add<UIComboBox>();
    add<UIRadialMenuStyle>();
    add<UIPopupMenuStyle>();
    add<UITabbedPaneStyle>();
    add<UITabSetStyle>();
    add<UIDropdownboxStyle>();
    add<UITooltipStyle>();
    add<UIRadialMenu>();
    add<UIPopupMenu>();
    add<UITabbedPane>();
    add<UITabSet>();
    add<UIDropdownbox>();
    add<UIGrid>();
}

void UIMenuSetup::installDependencyStandIns()
{
    // Button / ButtonStyle are the real classes, registered by the core UILoaderSetup::performSetup since the integration.
    // Data / DataSource / DataSourceContainer (and the list classes) are the real classes: their own registration (guarded against repeats)
    UIDataLoaders::registerAll();
}
