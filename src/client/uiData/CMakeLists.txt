# UI library data and list widgets: UIData / UIDataSource / UIDataSourceContainer, UIListStyle, UIList, UITableModel /
# UITableModelDefault, and UITable, UITableHeader, UIScrollbar, UISliderbase, UISliderbar, UISliderbarStyle.
add_library(swg_client_ui_data STATIC
    UIData.cpp
    UIDataSourceBase.cpp
    UIDataSource.cpp
    UIDataSourceContainer.cpp
    UIClockNotifier.cpp
    UIListStyle.cpp
    UIList.cpp
    UITableModel.cpp
    UITableModelDefault.cpp
    UISliderbarStyle.cpp
    UISliderbase.cpp
    UIScrollbar.cpp
    UISliderbar.cpp
    UITable.cpp
    UITableHeader.cpp
    UITreeViewStyle.cpp
    UITreeView_DataNode.cpp
    UITreeView.cpp
    UIDataLoaders.cpp)
target_include_directories(swg_client_ui_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_ui_data PUBLIC swg_client_ui)
target_compile_features(swg_client_ui_data PUBLIC cxx_std_17)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_ui_data)
elseif(MSVC)
    target_compile_options(swg_client_ui_data PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
