// UILoaderSetup.cpp -- see UILoaderSetup.h.
#include "UILoaderSetup.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICheckbox.h"
#include "UICheckboxStyle.h"
#include "UIColorEffector.h"
#include "UIComposite.h"
#include "UIDeformerHUD.h"
#include "UIDeformerRotate.h"
#include "UIDeformerWave.h"
#include "UIEllipse.h"
#include "UICursor.h"
#include "UICursorSet.h"
#include "UIFontCharacter.h"
#include "UIImage.h"
#include "UIImageFragment.h"
#include "UIImageFrame.h"
#include "UIImageStyle.h"
#include "UILoader.h"
#include "UILocationEffector.h"
#include "UINamespace.h"
#include "UIOpacityEffector.h"
#include "UIPage.h"
#include "UIPalette.h"
#include "UIProgressbar.h"
#include "UIProgressbarStyle.h"
#include "UIRectangleStyle.h"
#include "UIGridStyle.h"
#include "UIPie.h"
#include "UIPieStyle.h"
#include "UIRunner.h"
#include "UIRotationEffector.h"
#include "UIScrollLocationEffector.h"
#include "UISizeEffector.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"

namespace
{
    // static factory objects (the original's `const UIStandardLoader<T> gXxxLoader` globals, e.g. for Namespace)
    const UIStandardLoader<UINamespace> gNamespaceLoader;
    const UIStandardLoader<UIPage> gPageLoader;
    const UIStandardLoader<UIImageFragment> gImageFragmentLoader;
    const UIStandardLoader<UIImageFrame> gImageFrameLoader;
    const UIStandardLoader<UIImageStyle> gImageStyleLoader;
    const UIStandardLoader<UIFontCharacter> gFontCharacterLoader;
    const UIStandardLoader<UITextStyle> gTextStyleLoader;
    const UIStandardLoader<UIRectangleStyle> gRectangleStyleLoader;
    const UIStandardLoader<UIGridStyle> gGridStyleLoader;
    const UIStandardLoader<UIPieStyle> gPieStyleLoader;
    const UIStandardLoader<UIPie> gPieLoader;
    const UIStandardLoader<UIRunner> gRunnerLoader;
    const UIStandardLoader<UIPalette> gPaletteLoader;
    const UIStandardLoader<UIText> gTextLoader;
    const UIStandardLoader<UIImage> gImageLoader;
    const UITextStyleManagerLoader gTextStyleManagerLoader;
    // the control widgets
    const UIStandardLoader<UICursor> gCursorLoader;
    const UIStandardLoader<UICursorSet> gCursorSetLoader;
    const UIStandardLoader<UIButtonStyle> gButtonStyleLoader;
    const UIStandardLoader<UITextboxStyle> gTextboxStyleLoader;
    const UIStandardLoader<UICheckboxStyle> gCheckboxStyleLoader;
    const UIStandardLoader<UIButton> gButtonLoader;
    const UIStandardLoader<UITextbox> gTextboxLoader;
    const UIStandardLoader<UICheckbox> gCheckboxLoader;
    const UIStandardLoader<UIComposite> gCompositeLoader;
    // the effectors: each factory vtable is a pair {Create, destructor}
    const UIStandardLoader<UILocationEffector> gLocationEffectorLoader;
    const UIStandardLoader<UIScrollLocationEffector> gScrollLocationEffectorLoader;
    const UIStandardLoader<UISizeEffector> gSizeEffectorLoader;
    const UIStandardLoader<UIOpacityEffector> gOpacityEffectorLoader;
    const UIStandardLoader<UIColorEffector> gColorEffectorLoader;
    const UIStandardLoader<UIRotationEffector> gRotationEffectorLoader;
    // the deformers
    const UIStandardLoader<UIDeformerHUD> gDeformerHUDLoader;
    const UIStandardLoader<UIDeformerRotate> gDeformerRotateLoader;
    const UIStandardLoader<UIDeformerWave> gDeformerWaveLoader;
    // the remaining widget classes of the ui library
    const UIStandardLoader<UIEllipse> gEllipseLoader;
    const UIStandardLoader<UIProgressbar> gProgressbarLoader;
    const UIStandardLoader<UIProgressbarStyle> gProgressbarStyleLoader;

    std::vector<std::pair<const char *, const UILoaderExtension *> > &extensions()
    {
        static std::vector<std::pair<const char *, const UILoaderExtension *> > e;
        return e;
    }
}

void UILoaderSetup::performSetup(UILoader &loader)
{
    loader.AddToken(UINamespace::TypeName, &gNamespaceLoader);
    loader.AddToken(UIImageFragment::TypeName, &gImageFragmentLoader);
    loader.AddToken(UIImageFrame::TypeName, &gImageFrameLoader);
    loader.AddToken(UIImageStyle::TypeName, &gImageStyleLoader);
    loader.AddToken(UIFontCharacter::TypeName, &gFontCharacterLoader);
    loader.AddToken(UITextStyle::TypeName, &gTextStyleLoader);
    loader.AddToken(UIRectangleStyle::TypeName, &gRectangleStyleLoader);
    loader.AddToken(UIPalette::TypeName, &gPaletteLoader);
    loader.AddToken(UIPage::TypeName, &gPageLoader);
    loader.AddToken(UIText::TypeName, &gTextLoader);
    loader.AddToken(UIImage::TypeName, &gImageLoader);
    loader.AddToken(UITextStyleManager::TypeName, &gTextStyleManagerLoader);
    loader.AddToken(UICursor::TypeName, &gCursorLoader);
    loader.AddToken(UICursorSet::TypeName, &gCursorSetLoader);
    loader.AddToken(UIButtonStyle::TypeName, &gButtonStyleLoader);
    loader.AddToken(UITextboxStyle::TypeName, &gTextboxStyleLoader);
    loader.AddToken(UICheckboxStyle::TypeName, &gCheckboxStyleLoader);
    loader.AddToken(UIGridStyle::TypeName, &gGridStyleLoader);
    loader.AddToken(UIPieStyle::TypeName, &gPieStyleLoader);
    loader.AddToken(UIPie::TypeName, &gPieLoader);
    loader.AddToken(UIRunner::TypeName, &gRunnerLoader);
    loader.AddToken(UIButton::TypeName, &gButtonLoader);
    loader.AddToken(UITextbox::TypeName, &gTextboxLoader);
    loader.AddToken(UICheckbox::TypeName, &gCheckboxLoader);
    loader.AddToken(UIComposite::TypeName, &gCompositeLoader);
    loader.AddToken(UILocationEffector::TypeName, &gLocationEffectorLoader);
    loader.AddToken(UIScrollLocationEffector::TypeName, &gScrollLocationEffectorLoader);
    loader.AddToken(UISizeEffector::TypeName, &gSizeEffectorLoader);
    loader.AddToken(UIOpacityEffector::TypeName, &gOpacityEffectorLoader);
    loader.AddToken(UIColorEffector::TypeName, &gColorEffectorLoader);
    loader.AddToken(UIRotationEffector::TypeName, &gRotationEffectorLoader);
    loader.AddToken(UIDeformerHUD::TypeName, &gDeformerHUDLoader);
    loader.AddToken(UIDeformerRotate::TypeName, &gDeformerRotateLoader);
    loader.AddToken(UIDeformerWave::TypeName, &gDeformerWaveLoader);
    loader.AddToken(UIEllipse::TypeName, &gEllipseLoader);
    loader.AddToken(UIProgressbar::TypeName, &gProgressbarLoader);
    loader.AddToken(UIProgressbarStyle::TypeName, &gProgressbarStyleLoader);
    for (size_t i = 0; i < extensions().size(); ++i)
        loader.AddToken(extensions()[i].first, extensions()[i].second);
}

void UILoaderSetup::registerExtension(const char *tagName, const UILoaderExtension *extension)
{
    extensions().push_back(std::make_pair(tagName, extension));
}

const std::vector<std::pair<const char *, const UILoaderExtension *> > &UILoaderSetup::registeredExtensions() { return extensions(); }
