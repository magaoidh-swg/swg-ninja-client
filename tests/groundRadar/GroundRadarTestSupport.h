// GroundRadarTestSupport.h -- TEST-ONLY helpers shared by the ground radar tests: a page loader that knows the REAL widgets the radar page uses (Data, Button, Checkbox,
// Text, Image, CuiWidgetGroundRadar) plus a ColorEffector stand-in, a Shader that needs no graphics, and small string helpers.
#ifndef SWG_TESTS_GROUNDRADAR_SUPPORT_H
#define SWG_TESTS_GROUNDRADAR_SUPPORT_H

#include "CrcString.h"
#include "CuiWidgetGroundRadar.h"
#include "Shader.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <string>
#include <vector>

namespace GroundRadarTest
{
    inline UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    // ColorEffector (TUIColorEffector): the effector classes are not implemented
    class TestColorEffector : public UIUnknown
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIColorEffector || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "ColorEffector"; }
        virtual UIBaseObject *Clone() const { return new TestColorEffector; }
        virtual ~TestColorEffector() {}
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("ColorEffector", &m_effector);
            AddToken(CuiWidgetGroundRadar::TypeName, &m_radar);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<TestColorEffector> m_effector;
        UIStandardLoader<CuiWidgetGroundRadar> m_radar;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // a Shader without graphics: the radar only owns it (release) and hands it to the draw hook
    class TestShaderTemplate : public ShaderTemplate
    {
    public:
        TestShaderTemplate() : ShaderTemplate(PersistentCrcString("shader/test_radar.sht", true)) {}
        virtual bool isOpaqueSolid() const { return true; }
        virtual bool isCollidable() const { return false; }
        virtual bool castsShadows() const { return false; }
        virtual const Shader *fetchShader() const { return nullptr; }
        virtual Shader *fetchModifiableShader() const { return nullptr; }
    };

    class TestShader : public Shader
    {
    public:
        TestShader() : Shader(*new TestShaderTemplate) { ++s_alive; fetch(); }
        virtual Shader *convertToModifiableShader() const { return nullptr; }
        virtual bool obeysCustomizationData() const { return false; }
        virtual const StaticShader &prepareToView() const { return *static_cast<const StaticShader *>(nullptr); }     // never called: the draw hook intercepts
        virtual bool usesVertexShader() const { return false; }
        virtual const StaticShader *getStaticShader() const { return nullptr; }
        virtual StaticShader *getStaticShader() { return nullptr; }
        static int alive() { return s_alive; }
        virtual ~TestShader() { --s_alive; }

    private:
        static inline int s_alive = 0;
    };
}

#endif
