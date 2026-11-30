// UIMenuSetup.h -- registers the loader tags of the menu / tab classes with the UI loader.
#ifndef SWG_CLIENT_UIMENU_UIMENUSETUP_H
#define SWG_CLIENT_UIMENU_UIMENUSETUP_H

namespace UIMenuSetup
{
    void install();

    // test / stand-alone helper: registers the loader tags of the uiData dependency classes (Data, DataSource, DataSourceContainer, through the idempotent
    // UIDataLoaders::registerAll) so that pages with menus load with real children. Button / ButtonStyle are registered by the core loader setup.
    void installDependencyStandIns();
}

#endif
