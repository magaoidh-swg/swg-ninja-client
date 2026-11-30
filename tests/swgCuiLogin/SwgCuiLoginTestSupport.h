// SwgCuiLoginTestSupport.h -- TEST-ONLY helpers shared by the login tests: a page loader that knows the REAL control widgets (Button, Checkbox, Text, Textbox, Image
// Data, DataSource) plus stand-ins for the widgets other libraries own (Table = UITable, Viewer = CuiWidget3dObjectListViewer, Listbox = UIListbox), and the
// SwgCuiLoginHost hooks that record what the screens ask of the rest of the game.
#ifndef SWG_TESTS_SWGCUILOGIN_SUPPORT_H
#define SWG_TESTS_SWGCUILOGIN_SUPPORT_H

#include "SwgCuiLoginHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <list>
#include <map>
#include <string>
#include <vector>

namespace LoginTest
{
    inline std::vector<std::string> &events()
    {
        static std::vector<std::string> e;
        return e;
    }
    inline void record(const std::string &s) { events().push_back(s); }
    inline std::string joined()
    {
        std::string s;
        for (size_t i = 0; i < events().size(); ++i)
            s += (i ? "," : "") + events()[i];
        return s;
    }

    // UITable stand-in: selection + the SendCallback the real table does when the selection changes
    class TestTable : public UIUnknown
    {
    public:
        TestTable() : model(nullptr), selected(-1) {}
        virtual bool IsA(const UITypeID t) const { return t == TUITable || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "Table"; }
        virtual UIBaseObject *Clone() const { return new TestTable; }
        void select(int row)
        {
            selected = row;
            SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString());
        }
        UITableModelDefault *model;
        int selected;
        bool ignoreData = false, ignoreSorting = false;
        virtual ~TestTable() {}
    };

    // CuiWidget3dObjectListViewer stand-in
    class TestViewer : public UIUnknown
    {
    public:
        virtual const char *GetTypeName() const { return "Viewer"; }
        virtual UIBaseObject *Clone() const { return new TestViewer; }
        float pitch = 0.25f, yaw = 0.5f;
        void *object = nullptr;
        virtual ~TestViewer() {}
    };

    // UIListbox stand-in whose GetProperty answers the selected item's properties
    class TestListbox : public UIUnknown
    {
    public:
        TestListbox() : selected(-1) {}
        virtual bool IsA(const UITypeID t) const { return t == TUIListbox || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "Listbox"; }
        virtual UIBaseObject *Clone() const { return new TestListbox; }
        virtual bool GetProperty(const UILowerString &name, UIString &value) const
        {
            std::map<std::string, std::string>::const_iterator it = items.find(name.c_str());
            if (it != items.end() && selected >= 0)
            {
                value = UIString(it->second.begin(), it->second.end());
                return true;
            }
            return UIUnknown::GetProperty(name, value);
        }
        int selected;
        std::map<std::string, std::string> items;     // "selecteditem.filename" ... -> value of the selected item
        virtual ~TestListbox() {}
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
            AddToken("Textbox", &m_textbox);
            AddToken("Image", &m_image);
            AddToken("Table", &m_table);
            AddToken("Viewer", &m_viewer);
            AddToken("Listbox", &m_listbox);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<TestTable> m_table;
        UIStandardLoader<TestViewer> m_viewer;
        UIStandardLoader<TestListbox> m_listbox;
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

    // a table model with four text columns "col0".."col3" (the cluster and avatar tables), already linked to its container
    inline UITableModelDefault *makeModel(const char *const *types = nullptr)
    {
        static const char *const defaultTypes[4] = {"text", "text", "text", "text"};
        if (!types)
            types = defaultTypes;
        UIDataSourceContainer *container = new UIDataSourceContainer;
        container->Attach(nullptr);
        for (int c = 0; c < 4; ++c)
        {
            UIDataSource *ds = new UIDataSource;
            ds->Attach(nullptr);
            ds->SetName(std::string("col") + std::to_string(c));
            ds->SetProperty(UILowerString("Type"), UIString(types[c], types[c] + std::strlen(types[c])));
            container->AddChild(ds);
        }
        UITableModelDefault *model = new UITableModelDefault;
        model->Attach(nullptr);
        model->SetDataSourceContainer(container);
        return model;
    }

    // installs SwgCuiLoginHost table hooks that operate on TestTable widgets; `tableModel` is the model every table gets
    inline void installTableHooks(SwgCuiLoginHost::Services &s)
    {
        s.tableGetModel = [](UIWidget &t) -> UITableModelDefault * { return static_cast<TestTable &>(t).model; };
        s.tableGetLastSelectedRow = [](UIWidget &t) -> int { return static_cast<TestTable &>(t).selected; };
        s.tableSelectRow = [](UIWidget &t, int row) { record("select:" + std::to_string(row)); static_cast<TestTable &>(t).select(row); };
        s.tableSetIgnoreDataChanges = [](UIWidget &t, bool b) { static_cast<TestTable &>(t).ignoreData = b; };
        s.tableSetIgnoreSortingChanges = [](UIWidget &t, bool b) { static_cast<TestTable &>(t).ignoreSorting = b; };
        s.tableLink = [](UIWidget &) { record("link"); };
    }

    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }
}

#endif
