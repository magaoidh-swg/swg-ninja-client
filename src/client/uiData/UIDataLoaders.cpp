// UIDataLoaders.cpp -- see UIDataLoaders.h.
#include "UIDataLoaders.h"

#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIList.h"
#include "UIListStyle.h"
#include "UIScrollbar.h"
#include "UISliderbar.h"
#include "UISliderbarStyle.h"
#include "UITable.h"
#include "UITableHeader.h"
#include "UITableModelDefault.h"
#include "UITreeView.h"
#include "UITreeViewStyle.h"
#include "UILoaderExtension.h"
#include "UILoaderSetup.h"

namespace
{
    // the static factory objects (the original's `const UIStandardLoader<T> gXxxLoader` globals)
    const UIStandardLoader<UIDataSource> gDataSourceLoader;
    const UIStandardLoader<UIData> gDataLoader;
    const UIStandardLoader<UIDataSourceContainer> gDataSourceContainerLoader;
    const UIStandardLoader<UIListStyle> gListStyleLoader;
    const UIStandardLoader<UIList> gListLoader;
    const UIStandardLoader<UITableModelDefault> gTableModelDefaultLoader;
    const UIStandardLoader<UITable> gTableLoader;
    const UIStandardLoader<UITableHeader> gTableHeaderLoader;
    const UIStandardLoader<UIScrollbar> gScrollbarLoader;
    const UIStandardLoader<UISliderbar> gSliderbarLoader;
    const UIStandardLoader<UISliderbarStyle> gSliderbarStyleLoader;
    const UIStandardLoader<UITreeViewStyle> gTreeViewStyleLoader;
    const UIStandardLoader<UITreeView> gTreeViewLoader;
}

void UIDataLoaders::registerAll()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    UILoaderSetup::registerExtension(UIDataSource::TypeName, &gDataSourceLoader);
    UILoaderSetup::registerExtension(UIData::TypeName, &gDataLoader);
    UILoaderSetup::registerExtension(UIDataSourceContainer::TypeName, &gDataSourceContainerLoader);
    UILoaderSetup::registerExtension(UIListStyle::TypeName, &gListStyleLoader);
    UILoaderSetup::registerExtension(UIList::TypeName, &gListLoader);
    UILoaderSetup::registerExtension(UITableModelDefault::TypeName, &gTableModelDefaultLoader);
    UILoaderSetup::registerExtension(UITable::TypeName, &gTableLoader);
    UILoaderSetup::registerExtension(UITableHeader::TypeName, &gTableHeaderLoader);
    UILoaderSetup::registerExtension(UIScrollbar::TypeName, &gScrollbarLoader);
    UILoaderSetup::registerExtension(UISliderbar::TypeName, &gSliderbarLoader);
    UILoaderSetup::registerExtension(UISliderbarStyle::TypeName, &gSliderbarStyleLoader);
    UILoaderSetup::registerExtension(UITreeViewStyle::TypeName, &gTreeViewStyleLoader);
    UILoaderSetup::registerExtension(UITreeView::TypeName, &gTreeViewLoader);
}
