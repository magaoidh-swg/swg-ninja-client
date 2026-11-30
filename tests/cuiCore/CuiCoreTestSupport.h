// CuiCoreTestSupport.h -- TEST-ONLY helpers shared by cui_core_unit_test and the tests of other directories: stand-ins for the UI widget classes other libraries own (Data,
// DataSource, Button, Checkbox), a loader that knows them, a recording CuiWorkspaceHost and a CuiMediator subclass that counts its virtual calls.
#ifndef SWG_TESTS_CUICORE_SUPPORT_H
#define SWG_TESTS_CUICORE_SUPPORT_H

#include "CuiMediator.h"
#include "UIBaseObject.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <list>
#include <string>
#include <vector>

namespace CuiTest
{
    // UIData (TUIData): a property bag
    class TestData : public UIBaseObject
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIData || t == TUIObject; }
        virtual const char *GetTypeName() const { return "Data"; }
        virtual UIBaseObject *Clone() const { return new TestData; }
        virtual ~TestData() {}
    };

    // UIDataSource (TUIDataSource): a list of UIData children
    class TestDataSource : public UIBaseObject
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIDataSource || t == TUIObject; }
        virtual const char *GetTypeName() const { return "DataSource"; }
        virtual UIBaseObject *Clone() const { return new TestDataSource; }
        virtual bool AddChild(UIBaseObject *child)
        {
            child->Attach(this);
            child->SetParent(this);
            m_children.push_back(child);
            return true;
        }
        virtual void GetChildren(UIObjectList &out) const { out.assign(m_children.begin(), m_children.end()); }
        virtual unsigned long GetChildCount() const { return static_cast<unsigned long>(m_children.size()); }
        virtual ~TestDataSource() {}
    private:
        std::list<UIBaseObject *> m_children;
    };

    // UIButton / UICheckbox: widgets that answer IsA for their type id and can fire the control notifications
    class TestButton : public UIUnknown
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIButton || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "Button"; }
        virtual bool CanSelect() const { return IsSelectable(); }          // UIButton vtable slot 41: attribute bit 0x80000
        void press() { SendCallback(&UIEventCallback::OnButtonPressed, UILowerString()); }
        virtual ~TestButton() {}
    };

    class TestCheckbox : public UIUnknown
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUICheckbox || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "Checkbox"; }
        virtual bool CanSelect() const { return false; }                    // UICheckbox vtable slot 41
        void set() { SendCallback(&UIEventCallback::OnCheckboxSet, UILowerString()); }
        void unset() { SendCallback(&UIEventCallback::OnCheckboxUnset, UILowerString()); }
        virtual ~TestCheckbox() {}
    };

    // the loader the unit tests use: Page / Namespace (the UI library) plus the four stand-ins
    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
        }
    private:
        UIStandardLoader<TestData> m_data;
        UIStandardLoader<TestDataSource> m_dataSource;
        UIStandardLoader<TestButton> m_button;
        UIStandardLoader<TestCheckbox> m_checkbox;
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

    // records everything a mediator asks of its workspace
    class RecordingWorkspace : public CuiWorkspaceHost
    {
    public:
        RecordingWorkspace(UIPage &page) : enabled(true), m_page(page) {}
        bool enabled;
        std::vector<std::string> events;
        std::vector<const CuiMediator *> members;
        CuiMediator *typeResult = nullptr;
        virtual bool getEnabled() const { return enabled; }
        virtual void updateGlow() { events.push_back("updateGlow"); }
        virtual bool hasMediator(const CuiMediator &m) const
        {
            for (size_t i = 0; i < members.size(); ++i)
                if (members[i] == &m)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &m) { events.push_back("add"); members.push_back(&m); }
        virtual void focusMediator(CuiMediator &, bool f) { events.push_back(f ? "focus1" : "focus0"); }
        virtual void close(CuiMediator &m) { events.push_back("close"); m.close(); }
        virtual void iconify(CuiMediator &) { events.push_back("iconify"); }
        virtual void maximize(CuiMediator &) { events.push_back("maximize"); }
        virtual void restore(CuiMediator &) { events.push_back("restore"); }
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { events.push_back("findByType"); return typeResult; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &r, bool) { events.push_back("autoPosition"); lastRect = r; }
        UIRect lastRect;
        std::string joined() const
        {
            std::string s;
            for (size_t i = 0; i < events.size(); ++i)
                s += (i ? "," : "") + events[i];
            return s;
        }
    private:
        UIPage &m_page;
    };

    // a mediator that counts its virtual calls
    class TestMediator : public CuiMediator
    {
    public:
        TestMediator(const char *name, UIPage &page)
            : CuiMediator(name, page), activateCalls(0), deactivateCalls(0), updateCalls(0), closeCalls(0), saveCalls(0), loadCalls(0)
        {
        }
        explicit TestMediator(UIPage &page) : CuiMediator("TestMediator", page), activateCalls(0), deactivateCalls(0), updateCalls(0), closeCalls(0), saveCalls(0), loadCalls(0) {}
        int activateCalls, deactivateCalls, updateCalls, closeCalls, saveCalls, loadCalls;
        bool *deadFlag = nullptr;                                   // set by the destructor
        virtual ~TestMediator() { if (deadFlag) *deadFlag = true; }

        using CuiMediator::setInputToggleActive;
        using CuiMediator::setKeyboardInputActive;
        using CuiMediator::setPointerInputActive;
        using CuiMediator::setState;
        using CuiMediator::removeState;
        using CuiMediator::setLockedAspectRatio;
        using CuiMediator::registerMediatorObject;
        using CuiMediator::isRegisteredMediatorObject;
        using CuiMediator::startPopupHelp;
        using CuiMediator::stopPopupHelp;
        using CuiMediator::loadSizeLocation;
        using CuiMediator::getButtonClose;

        virtual bool close() { ++closeCalls; return CuiMediator::close(); }
        virtual void update(float dt) { ++updateCalls; CuiMediator::update(dt); }
        virtual void saveSettings() const { ++const_cast<TestMediator *>(this)->saveCalls; CuiMediator::saveSettings(); }
        virtual void loadSettings() { ++loadCalls; CuiMediator::loadSettings(); }

    protected:
        virtual void performActivate() { ++activateCalls; }
        virtual void performDeactivate() { ++deactivateCalls; }
    };

    // a mediator that is also a UIEventCallback, so getCallbackObject() finds it
    class CallbackMediator : public TestMediator, public UIEventCallback
    {
    public:
        explicit CallbackMediator(UIPage &page) : TestMediator("CallbackMediator", page), buttonPresses(0), checkboxSets(0) {}
        int buttonPresses, checkboxSets;
        virtual void OnButtonPressed(UIWidget *) { ++buttonPresses; }
        virtual void OnCheckboxSet(UIWidget *) { ++checkboxSets; }
        virtual ~CallbackMediator() {}
    };
}


// ---- in-memory IFF files for the DataTable the CuiSoundManager reads ----------------------------------------------------------------------------------------
#include "IffSource.h"
#include <cstdint>
#include <map>

namespace iffw
{
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        s += std::string(type, 4);
        s += children;
        return s;
    }
}

class LayeredProvider : public IffProvider
{
public:
    std::map<std::string, std::string> files;
    bool exists(const std::string &p) const override { return files.count(p) != 0; }
    bool read(const std::string &p, std::vector<uint8_t> &out) const override
    {
        std::map<std::string, std::string>::const_iterator i = files.find(p);
        if (i == files.end())
            return false;
        out.assign(i->second.begin(), i->second.end());
        return true;
    }
};
#endif
