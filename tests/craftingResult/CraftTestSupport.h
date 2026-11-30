// CraftTestSupport.h -- TEST-ONLY helpers of the crafting result tests: a page loader that knows the control widgets of the crafting pages (and recording stand-ins for the 3D object
// list viewer and the UIRunner, which the UI library does not have), a scripted CraftResultHost (the CuiCraftManager statics and the object services), a recording colour
// picker, an in-memory string table set and a recording workspace that lets CuiMediatorFactory::activateInWorkspace create stub mediators.
#ifndef SWG_TESTS_CRAFTINGRESULT_SUPPORT_H
#define SWG_TESTS_CRAFTINGRESULT_SUPPORT_H

#include "AbstractFile.h"
#include "CraftResultHost.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "ExamineHost.h"
#include "LocalizationManager.h"
#include "TreeFileFactory.h"
#include "TangibleObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITable.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace CraftTest
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // ---- in-memory string tables (the localization manager reads string/en/<table>.stf from a memory file factory) -------------------------------------------------
    inline void installLocalization(const std::map<std::string, std::map<std::string, std::string> > &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (std::map<std::string, std::map<std::string, std::string> >::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<uint8_t> v;
            auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
            put32(0xabcd);
            v.push_back(1);
            put32(100);
            put32(static_cast<uint32_t>(t->second.size()));
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(0);
                put32(static_cast<uint32_t>(i->second.size()));
                for (size_t k = 0; k < i->second.size(); ++k)
                {
                    v.push_back(static_cast<uint8_t>(i->second[k]));
                    v.push_back(0);
                }
            }
            id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(static_cast<uint32_t>(i->first.size()));
                for (size_t k = 0; k < i->first.size(); ++k)
                    v.push_back(static_cast<uint8_t>(i->first[k]));
            }
            f->add("string/en/" + t->first + ".stf", v);
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ---- stand-ins for widget classes the UI library does not have ---------------------------------------------------------------------------------------------------
    // the "runnerRisk" widget of the experiment page: a page whose type name is "Runner" (what the loader makes of the tag in the installed assets)
    class FakeRunner : public UIPage
    {
    public:
        virtual const char *GetTypeName() const { return "Runner"; }
        virtual UIBaseObject *Clone() const { return new FakeRunner; }
    };

    // CuiWidget3dObjectListViewer as SwgCuiCraftCustomize drives it
    class FakeObjectViewer : public UIPage, public CraftResultHost::ObjectListViewer
    {
    public:
        FakeObjectViewer() : pitch(0.25f) {}
        virtual UIWidget &widget() { return *this; }
        virtual float getCameraPitch() const { return pitch; }
        virtual void setCameraLodBias(float b) { char t[48]; std::snprintf(t, sizeof(t), "lod:%g", static_cast<double>(b)); calls.push_back(t); }
        virtual void setAutoZoomOutOnly(bool b) { calls.push_back(std::string("autoZoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { calls.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        virtual void setAlterObjects(bool b) { calls.push_back(std::string("alterObjects:") + (b ? "1" : "0")); }
        virtual void setCameraLookAtCenter(bool b) { calls.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { calls.push_back(std::string("dragYawOk:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float) { calls.push_back("rotateSpeed"); }
        virtual void setCameraForceTarget(bool b) { calls.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObj(bool b) { calls.push_back(std::string("transformToObj:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { calls.push_back(std::string("lodBiasOverride:") + (b ? "1" : "0")); }
        virtual void setCameraPitch(float) { calls.push_back("pitch"); }
        virtual void setObject(Object *o) { calls.push_back(o ? "setObject" : "setObject:null"); }
        virtual void recomputeZoom() { calls.push_back("recomputeZoom"); }
        virtual void clearObjects() { objects.clear(); calls.push_back("clearObjects"); }
        virtual void addObject(Object &o) { objects.push_back(&o); calls.push_back("addObject"); }
        virtual void setViewDirty(bool b) { calls.push_back(std::string("viewDirty:") + (b ? "1" : "0")); }

        virtual const char *GetTypeName() const { return "CuiWidget3dObjectListViewer"; }
        virtual UIBaseObject *Clone() const { return new FakeObjectViewer; }

        std::string joined() const
        {
            std::string s;
            for (size_t i = 0; i < calls.size(); ++i)
                s += (i ? "," : "") + calls[i];
            return s;
        }
        float pitch;
        std::vector<Object *> objects;
        std::vector<std::string> calls;
    };

    // UIVolumePage stand-in (the UI library has no UIVolumePage class): a page that answers the volume page type id, loaded from the tag "TestVolumePage"; the
    // tag "VolumePage" stays unknown, as in the installed assets
    class TestVolumePage : public UIPage
    {
    public:
        virtual bool IsA(const UITypeID type) const { return type == TUIVolumePage || UIPage::IsA(type); }
        virtual const char *GetTypeName() const { return "VolumePage"; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("TestVolumePage", &m_volumePage);
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Textbox", &m_textbox);
            AddToken("Checkbox", &m_checkbox);
            AddToken("ComboBox", &m_combo);
            AddToken("Sliderbar", &m_slider);
            AddToken("Table", &m_table);
            AddToken("Runner", &m_runner);
            AddToken("CuiWidget3dObjectListViewer", &m_viewer);
            AddToken("CuiWidget3dObjectViewer", &m_viewerPlain);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIComboBox> m_combo;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<FakeRunner> m_runner;
        UIStandardLoader<FakeObjectViewer> m_viewer;
        UIStandardLoader<UIPage> m_viewerPlain;
        UIStandardLoader<TestVolumePage> m_volumePage;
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

    template <class T> inline T *child(UIBaseObject &parent, const char *path)
    {
        return dynamic_cast<T *>(parent.GetObjectFromPath(path));
    }

    // ---- the pages: the CodeData names of the constructors ----------------------------------------------------------------------------------------------------------
    // the pageMediatorInfo child page SwgCuiInventoryInfo binds: content, label, textAttribs, textDesc
    inline std::string infoPageDoc(const char *name)
    {
        return std::string("<Page Name='") + name + "' Size='300,300'><Data Name='CodeData' content='content' label='label' textAttribs='textAttribs' textDesc='textDesc'/>"
               "<Composite Name='content' Size='300,200'/><Text Name='label'/><Text Name='textAttribs'/><Text Name='textDesc'/></Page>";
    }

    // the widgets SwgCuiCraftExperiment binds: buttonNext, buttonExperiment, attribSample, compositeAttribs, runnerRisk, textRiskPercent, ComplexityCur, textPointsCur, textComplexityCur,
    // compositePoints, sampleExpPoint, pageMediatorInfo.  attribSample is the page each Attrib binds: pageCur / pageMax / pageResourceMax / pageExp (ten percent pages with a button "b") / pageInner /
    // textName / textValue.
    inline std::string experimentDoc()
    {
        std::string percents;
        for (int i = 0; i < 10; ++i)
        {
            char b[160];
            std::snprintf(b, sizeof(b), "<Page Name='p%d' Size='10,10'><Button Name='b' Size='10,10'/></Page>", i);
            percents += b;
        }
        return "<Page Name='top' Size='800,600'><Page Name='experiment' Size='800,600'>"
               "<Data Name='CodeData' buttonNext='buttonNext' buttonExperiment='buttonExperiment' attribSample='attribSample' compositeAttribs='compositeAttribs' runnerRisk='runnerRisk' "
               "textRiskPercent='textRiskPercent' ComplexityCur='barHolder.ComplexityCur' textPointsCur='textPointsCur' textComplexityCur='textComplexityCur' compositePoints='pointsHolder.compositePoints' "
               "sampleExpPoint='sampleExpPoint' pageMediatorInfo='pageMediatorInfo'/>"
               "<Button Name='buttonNext'/><Button Name='buttonExperiment'/>"
               "<Page Name='attribSample' Size='400,20'><Data Name='CodeData' pageCur='pageInner.pageMaxHolder.pageCur' pageMax='pageInner.pageMaxHolder.pageMax' pageResourceMax='pageInner.pageMaxHolder.pageResourceMax' pageExp='pageExp' pageInner='pageInner' "
               "textName='textName' textValue='textValue'/>"
               "<Page Name='pageInner' Size='200,20'><Page Name='pageMaxHolder' Size='200,20'><Page Name='pageMax' Size='200,20'/><Page Name='pageResourceMax' Size='160,20'/><Page Name='pageCur' Size='160,20'/></Page></Page>"
               "<Composite Name='pageExp' Size='100,20'>" + percents + "</Composite><Text Name='textName'/><Text Name='textValue'/></Page>"
               "<Composite Name='compositeAttribs' Size='400,200'/>"
               "<Runner Name='runnerRisk'/><Text Name='textRiskPercent'/>"
               "<Page Name='barHolder' Size='20,100'><Page Name='ComplexityCur' Size='20,10'/></Page>"
               "<Text Name='textPointsCur'/><Text Name='textComplexityCur'/>"
               "<Page Name='pointsHolder' Size='200,20'><Composite Name='compositePoints' Size='200,20'/></Page><Page Name='sampleExpPoint' Size='10,10'/>" +
               infoPageDoc("pageMediatorInfo") + "</Page></Page>";
    }

    // the widgets SwgCuiCraftOption binds: ButtonSchematic, buttonPrototype, buttonExperiment
    inline std::string optionDoc()
    {
        return "<Page Name='top' Size='800,600'><Page Name='option' Size='400,300'>"
               "<Data Name='CodeData' ButtonSchematic='bs' buttonPrototype='bp' buttonExperiment='be'/>"
               "<Button Name='bs'/><Button Name='bp'/><Button Name='be'/></Page></Page>";
    }

    inline std::string customizeDoc(bool withViewer)
    {
        std::string pickers, pickerNames;
        for (int i = 0; i < 4; ++i)
        {
            char b[120];
            std::snprintf(b, sizeof(b), "<Page Name='cp%d' Size='50,50'/>", i);
            pickers += b;
            std::snprintf(b, sizeof(b), " colorPicker%d='custom.cp%d'", i, i);
            pickerNames += b;
        }
        return "<Page Name='top' Size='800,600'><Page Name='customize' Size='800,600'>"
               "<Data Name='CodeData' buttonNext='bNext' buttonPractice='bPractice' textboxName='tbName' textboxLimit='tbLimit' buttonCancel='bCancel' buttonReset='bReset' "
               "comboAppearance='combo' sliderLimit='slider' compositeColor='cc' checkPractice='check' pageCustom='custom' viewer='viewer' info='info'" + pickerNames + "/>"
               "<Button Name='bNext'/><Button Name='bPractice'/><Textbox Name='tbName'/><Textbox Name='tbLimit'/><Button Name='bCancel'/><Button Name='bReset'/>"
               "<DataSource Name='ds'/><ComboBox Name='combo' DataSource='ds'/><Sliderbar Name='slider'/><Composite Name='cc' Size='100,100'/><Checkbox Name='check'/>"
               "<Page Name='custom' Size='200,200'>" + pickers + "</Page>" +
               (withViewer ? "<CuiWidget3dObjectListViewer Name='viewer' Size='200,200'/>" : "<CuiWidget3dObjectViewer Name='viewer' Size='200,200'/>") +
               infoPageDoc("info") + "</Page></Page>";
    }

    // the widgets SwgCuiCraftSummary binds: buttonNext, table, pageSampleBar, textSuccess, pageMediatorInfo
    inline std::string summaryDoc()
    {
        return "<Page Name='top' Size='800,600'><Page Name='summary' Size='800,600'>"
               "<Data Name='CodeData' buttonNext='bNext' table='table' pageSampleBar='sampleBar' textSuccess='tSuccess' pageMediatorInfo='pageMediatorInfo'/>"
               "<Button Name='bNext'/><Table Name='table' Size='400,200'/><Page Name='sampleBar' Size='120,10'><Image Name='value' Size='5,10' Location='5,0'/></Page>"
               "<Text Name='tSuccess'/>" + infoPageDoc("pageMediatorInfo") + "</Page></Page>";
    }

    // ---- a recording colour picker ----------------------------------------------------------------------------------------------------------------------------------
    class FakeColorPicker : public CraftResultHost::ColorPicker
    {
    public:
        FakeColorPicker(int number, std::vector<std::string> &log) : number(number), refs(1), active(false), value(0), log(log) {}
        virtual void fetch() { ++refs; }
        virtual void release() { if (--refs == 0) { log.push_back(tag("deleted")); delete this; } }
        virtual bool isActive() const { return active; }
        virtual void activate() { active = true; log.push_back(tag("activate")); }
        virtual void deactivate() { active = false; log.push_back(tag("deactivate")); }
        virtual void setLinkedObjects(const std::vector<Watcher<TangibleObject> > &objects, bool update)
        {
            log.push_back(tag("linked:" + std::to_string(objects.size()) + (update ? ":1" : ":0")));
        }
        virtual void setAutoForceColumns(bool on) { log.push_back(tag(std::string("autoForceColumns:") + (on ? "1" : "0"))); }
        virtual void setTarget(const NetworkId &object, const std::string &variable, int minIndex, int maxIndex)
        {
            targetObject = object;
            targetVariable = variable;
            log.push_back(tag("target:" + variable + ":" + std::to_string(minIndex) + ":" + std::to_string(maxIndex)));
        }
        virtual void updateCellSizes() { log.push_back(tag("updateCellSizes")); }
        virtual int getValue() const { return value; }
        virtual const std::string &getTargetVariable() const { return targetVariable; }

        std::string tag(const std::string &s) const { return "picker" + std::to_string(number) + ":" + s; }
        int number;
        int refs;
        bool active;
        int value;
        NetworkId targetObject;
        std::string targetVariable;
        std::vector<std::string> &log;
    };
}

#endif
