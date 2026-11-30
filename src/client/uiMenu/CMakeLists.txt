# UI library menus and tabs: UIRadialMenu(+Style), UIPopupMenu(+Style), UITabbedPane(+Style), UITabSet(+Style), UIComboBox, UIDropdownbox(+Style)
# UITooltipStyle.
#
# UIListbox, UIListboxStyle, UITemplate and UITemplateCache are the real classes; the former stand-ins in deps/ are gone.
# UIButton / UIButtonStyle are the real classes of swg_client_ui since the integration.
# UIData / UIDataSource / UIDataSourceContainer / UIList / UIScrollbar / UISliderbarStyle and UIMessage are the real classes of swg_client_ui_data / swg_client_ui.
if(NOT TARGET swg_client_ui_data)
    message(FATAL_ERROR "src/client/uiMenu needs swg_client_ui_data (src/client/uiData): add it first")
endif()

add_library(swg_client_ui_menu STATIC
    UIRadialMenuStyle.cpp
    UIPopupMenuStyle.cpp
    UITabbedPaneStyle.cpp
    UITabSetStyle.cpp
    UIDropdownboxStyle.cpp
    UITooltipStyle.cpp
    UIMenuContext.cpp
    UITabSet.cpp
    UITabbedPane.cpp
    UIDropdownbox.cpp
    UITemplate.cpp
    UITemplateCache.cpp
    UIListboxStyle.cpp
    UIListbox.cpp
    UIGrid.cpp
    UIComboBox.cpp
    UIMenuSetup.cpp
    UIPopupMenu.cpp
    UIRadialMenu.cpp)
target_include_directories(swg_client_ui_menu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_ui_menu PUBLIC swg_client_ui swg_client_ui_data)
target_compile_features(swg_client_ui_menu PUBLIC cxx_std_17)
foreach(t swg_client_ui_menu)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${t})
    elseif(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
