# UI library core (client "ui" toolkit): object model, property system, .ui/.inc loader, Page/Widget geometry.
add_library(swg_client_ui STATIC
    UIString.cpp
    UITypes.cpp
    UILowerString.cpp
    UIOutputStream.cpp
    UIUtils.cpp
    UIBaseObject.cpp
    UIPacking.cpp
    UIWidget.cpp
    UIScriptEngine.cpp
    UIPage.cpp
    UINamespace.cpp
    UIUnknown.cpp
    UIManager.cpp
    UILoaderToken.cpp
    UILoader.cpp
    UILoaderSetup.cpp
    UIStyle.cpp
    UIClock.cpp
    UISystemDependancies.cpp
    UICanvas.cpp
    UIImageFragment.cpp
    UIImageFrame.cpp
    UIImageStyle.cpp
    UIImage.cpp
    UIRectangleStyle.cpp
    UIGridStyle.cpp
    UIRunner.cpp
    UIPie.cpp
    UIPieStyle.cpp
    UIWidgetRectangleStyles.cpp
    UIRenderState.cpp
    UIWidgetRender.cpp
    UIFontCharacter.cpp
    UITextStyle.cpp
    UIPalette.cpp
    UITextStyleManager.cpp
    UIText.cpp
    UINotification.cpp
    UIMessage.cpp
    UIWidgetStyle.cpp
    UIButtonStyle.cpp
    UIButton.cpp
    UICheckboxStyle.cpp
    UICursor.cpp
    UICursorSet.cpp
    UICheckbox.cpp
    UIComposite.cpp
    UITextboxStyle.cpp
    UITextbox.cpp
    UIClipboard.cpp
    UIEffector.cpp
    UIOpacityEffector.cpp
    UILocationEffector.cpp
    UIScrollLocationEffector.cpp
    UISizeEffector.cpp
    UIColorEffector.cpp
    UIRotationEffector.cpp
    UIDeformer.cpp
    UIDeformerHUD.cpp
    UIDeformerRotate.cpp
    UIDeformerWave.cpp
    UIBoundary.cpp
    UIBoundaryPolygon.cpp
    UIWidgetBoundaries.cpp
    UIEllipse.cpp
    UIProgressbar.cpp
    UIProgressbarStyle.cpp)
target_include_directories(swg_client_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(swg_client_ui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../shared/foundation)
target_compile_features(swg_client_ui PUBLIC cxx_std_17)
# UISystemDependancies' timer period (timeBeginPeriod / timeEndPeriod, WINMM)
if(WIN32)
    target_link_libraries(swg_client_ui PUBLIC winmm)
endif()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_ui)
elseif(MSVC)
    target_compile_options(swg_client_ui PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

