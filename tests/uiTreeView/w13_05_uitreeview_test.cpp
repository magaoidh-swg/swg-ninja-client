// w13_05_uitreeview_test -- UITreeView / UITreeViewStyle / UITreeView::DataNode and the UIDeformer family with hand-derived expectations.
//
// Hand derivation notes (all constants are those of the original):
//   tree under the root R:  A (Expanded, children A1, A2 (Selectable false))   B (collapsed, child B1)   C (Underline, ColorIndex 1)
//     pre-order row numbers (every node): A 0, A1 1, A2 2, B 3, B1 4, C 5.  The visible rows skip B1 (its number 4 is consumed): A 0, A1 1, A2 2, B 3, C 5.
//     GetDataSourceContainerAtRow(row) is getNthChild(root, row + 1): the (row+1)-th container in pre-order below the root, hidden ones included: row 4 = B1, row 5 = C.
//     GetDataNodeAtRow(row) walks the visible rows with a plain counter: row 4 = C.
//   style defaults: cell height 16, padding 2,2, indentation 16: row k spans y in [1 + 18k, 19 + 18k) of the list; the cache root is depth 1, A is depth 2.
//   wave:    sin(pi/180 * (time + x) * rate) * strength, the rate / strength interpolated by time / duration; the clock adds 1/60 per notification
//   HUD:     y += fastSqrt(((x - w/2)/w)^2 + shift) * scale with fastSqrt(v) = float((int bits(v) >> 1) + 0x1fc00000): fastSqrt(0.25) = 0.5 exactly
//   rotate:  focus = centre of the target's world rect; angle = start rotation - atan2(dx, dy); the point goes round the focus
#include "TestHarness.h"

#include "UIButton.h"
#include "RecordingCanvas.h"
#include "UIClock.h"
#include "../../src/client/ui/UIImage.h"
#include "UIDataLoaders.h"
#include "UIDataSourceContainer.h"
#include "UIDeformerHUD.h"
#include "UIDeformerRotate.h"
#include "UIDeformerWave.h"
#include "UIEventCallback.h"
#include "UILoader.h"
#include "UILoaderSetup.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIOutputStream.h"
#include "UIPage.h"
#include "UITreeView.h"
#include "UITreeViewStyle.h"
#include "UITreeView_DataNode.h"
#include "UIUnknown.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }
    std::string get(const UIBaseObject &o, const char *name)
    {
        UIString v;
        return o.GetProperty(UILowerString(name), v) ? N(v) : std::string("<none>");
    }
    bool nearly(float a, float b, float tolerance = 1e-3f) { return std::fabs(a - b) <= tolerance; }

    // UICanvas has a protected destructor: reference counted like every UI object
    struct CanvasRef
    {
        UICanvas *c;
        CanvasRef(int w, int h) : c(new RecordingCanvas(UISize(w, h))) { c->Attach(nullptr); }
        ~CanvasRef() { c->Detach(nullptr); }
    };

    struct Callback : public UIEventCallback
    {
        int selection;
        std::vector<int> toggled;
        Callback() : selection(0) {}
        virtual void OnGenericSelectionChanged(UIWidget *) { ++selection; }
        virtual void OnTreeRowExpansionToggled(UIWidget *, int row) { toggled.push_back(row); }
    };

    UIDataSourceContainer *node(UIDataSourceContainer &parent, const char *name, const char *text)
    {
        UIDataSourceContainer *const c = new UIDataSourceContainer;
        c->SetName(name);
        c->SetProperty(UILowerString("LocalText"), W(text));
        parent.AddChild(c);
        return c;
    }

    struct Fixture
    {
        UIDataSourceContainer *root, *A, *A1, *A2, *B, *B1, *C;
        UITreeViewStyle *style;
        UITreeView *tree;
        Callback cb;
        Fixture()
        {
            root = new UIDataSourceContainer;
            root->Attach(nullptr);
            A = node(*root, "A", "Alpha");
            A->SetProperty(UILowerString("Expanded"), W("true"));
            A1 = node(*A, "A1", "Alpha One");
            A2 = node(*A, "A2", "Alpha Two");
            A2->SetProperty(UILowerString("Selectable"), W("false"));
            B = node(*root, "B", "Beta");
            B1 = node(*B, "B1", "Beta One");
            C = node(*root, "C", "Gamma");
            C->SetProperty(UILowerString("Underline"), W("true"));
            C->SetProperty(UILowerString("ColorIndex"), W("1"));
            style = new UITreeViewStyle;
            style->Attach(nullptr);
            tree = new UITreeView;
            tree->Attach(nullptr);
            tree->AddCallback(&cb);
            tree->SetStyle(style);
            tree->SetSize(UISize(200, 100));
            tree->SetDataSourceContainer(root, true);
        }
        ~Fixture()
        {
            tree->RemoveCallback(&cb);
            tree->Detach(nullptr);
            style->Detach(nullptr);
            root->Detach(nullptr);
        }
        std::string textAt(long row)
        {
            UITreeView::DataNode *const n = tree->GetDataNodeAtRow(row);
            return n ? N(n->text) : std::string("<null>");
        }
        bool press(UIMessage::MessageType type, int x, int y, unsigned short key = 0, bool ctrl = false, bool shift = false)
        {
            UIMessage m;
            m.Type = type;
            m.MouseCoords = UIPoint(x, y);
            m.Keystroke = key;
            m.Modifiers.LeftControl = ctrl;
            m.Modifiers.LeftShift = shift;
            return tree->ProcessMessage(m);
        }
    };

    // ------------------------------------------------------------------------------------------------------------------------ the data nodes
    void testDataNodes()
    {
        Fixture f;
        UITreeView::DataNode *const rootNode = f.tree->GetDataCache();
        CHECK(rootNode != nullptr);
        CHECK(rootNode && rootNode->expanded);
        CHECK_EQ(rootNode->countAllChildren(), 6);
        CHECK_EQ(rootNode->countAllVisibleChildren(), 5);
        CHECK_EQ(rootNode->countDepth(), 1);
        CHECK_EQ(static_cast<int>(rootNode->children.size()), 3);
        UITreeView::DataNode *const a = rootNode->children[0];
        CHECK_EQ(N(a->text), std::string("Alpha"));
        CHECK(a->expanded);
        CHECK(a->selectable);
        CHECK_EQ(a->countDepth(), 2);
        CHECK_EQ(a->children[0]->countDepth(), 3);
        CHECK(!a->children[1]->selectable);                                     // A2: Selectable false
        UITreeView::DataNode *const c = rootNode->children[2];
        CHECK(c->underline);
        CHECK_EQ(c->colorIndex, 1);
        CHECK(!rootNode->children[1]->expanded);                                // B

        // visible iteration: the hidden B1 consumes row number 4
        {
            UITreeView::DataNode::Iterator it(rootNode, true);
            it.skip();
            const char *const expected[] = { "Alpha", "Alpha One", "Alpha Two", "Beta", "Gamma" };
            const int expectedIndex[] = { 0, 1, 2, 3, 5 };
            for (int i = 0; i < 5; ++i)
            {
                UITreeView::DataNode *n = it.next();
                CHECK(n != nullptr);
                if (n)
                    CHECK_EQ(N(n->text), std::string(expected[i]));
                CHECK_EQ(it.getIndex(), expectedIndex[i]);
            }
            CHECK(it.next() == nullptr);
        }
        // everything
        {
            UITreeView::DataNode::Iterator it(rootNode, false);
            it.skip();
            int count = 0;
            while (UITreeView::DataNode *n = it.next())
            {
                CHECK_EQ(it.getIndex(), count);
                (void)n;
                ++count;
            }
            CHECK_EQ(count, 6);
        }
        // advance: the count-th node after the current one, only when its index is exactly current + count
        {
            UITreeView::DataNode::Iterator it(rootNode, true);
            it.skip();
            UITreeView::DataNode *n = it.advance(3);                              // A, A1, A2 -> the third
            CHECK(n && N(n->text) == "Alpha Two");
            UITreeView::DataNode::Iterator it2(rootNode, true);
            it2.skip();
            CHECK(it2.advance(5) == nullptr);                                     // the fifth visible node (C) has index 5, not 4
            UITreeView::DataNode::Iterator it3(rootNode, true);
            it3.skip();
            CHECK(it3.advance(0) == nullptr);
        }
    }

    // ------------------------------------------------------------------------------------------------------------------------ the tree
    void testTreeRows()
    {
        Fixture f;
        CHECK_EQ(f.tree->GetRowCount(), 6);
        CHECK(f.tree->GetDataSourceContainer() == f.root);
        CHECK_EQ(f.textAt(0), std::string("Alpha"));
        CHECK_EQ(f.textAt(3), std::string("Beta"));
        CHECK_EQ(f.textAt(4), std::string("Gamma"));                              // the plain counter of GetDataNodeAtRow
        CHECK_EQ(f.textAt(5), std::string("<null>"));
        CHECK(f.tree->GetDataSourceContainerAtRow(0) == f.A);
        CHECK(f.tree->GetDataSourceContainerAtRow(1) == f.A1);
        CHECK(f.tree->GetDataSourceContainerAtRow(3) == f.B);
        CHECK(f.tree->GetDataSourceContainerAtRow(4) == f.B1);                    // pre-order: hidden rows count
        CHECK(f.tree->GetDataSourceContainerAtRow(5) == f.C);
        CHECK(f.tree->GetDataSourceContainerAtRow(6) == nullptr);
        CHECK(f.tree->GetDataSourceContainerAtRow(-1) == nullptr);

        int row = -9;
        UITreeView::DataNode *found = f.tree->FindDataNodeByDataSource(*f.C, row);
        CHECK(found && N(found->text) == "Gamma");
        CHECK_EQ(row, 5);
        found = f.tree->FindDataNodeByDataSource(*f.B1, row);
        CHECK(found && N(found->text) == "Beta One");                             // the search looks at hidden nodes too
        CHECK_EQ(row, 4);

        // the extent: 5 visible rows of 16 + 2
        UISize extent(0, 0);
        f.tree->GetScrollExtent(extent);
        CHECK_EQ(extent.y, 100);                                                    // the widget clamps the scroll extent to its own height (100 > 90)
        CHECK_EQ(extent.x, 200);
        CHECK_EQ(f.tree->GetListExtent().y, 90);

        // expanding B shows B1
        UITreeView::DataNode *const b = f.tree->GetDataNodeAtRow(3);
        CHECK(b && N(b->text) == "Beta");
        CHECK(!f.tree->SetNodeExpanded(*b, 3, true, false));
        CHECK_EQ(f.tree->GetDataCache()->countAllVisibleChildren(), 6);
        // ExpandParentNodes opens the ancestors and refreshes the extent
        UITreeView::DataNode *const hidden = f.tree->FindDataNodeByDataSource(*f.A1, row);
        CHECK(hidden != nullptr);
        f.tree->SetNodeExpanded(*f.tree->GetDataNodeAtRow(0), 0, false, false);
        CHECK_EQ(f.tree->GetDataCache()->countAllVisibleChildren(), 4);
        f.tree->ExpandParentNodes(*hidden);
        CHECK_EQ(f.tree->GetDataCache()->countAllVisibleChildren(), 6);
        f.tree->GetScrollExtent(extent);
        CHECK_EQ(extent.y, 6 * 18);
        f.tree->SetAllRowsExpanded(false);
        CHECK_EQ(f.tree->GetDataCache()->countAllVisibleChildren(), 3);
        f.tree->SetAllRowsExpanded(true);
        CHECK_EQ(f.tree->GetDataCache()->countAllVisibleChildren(), 6);

        // the expansion state is written back to the data objects when the rows are rebuilt
        f.tree->SetAllRowsExpanded(false);
        f.tree->SetDataSourceContainer(f.root, true);
        CHECK_EQ(get(*f.A, "Expanded"), std::string("false"));
        CHECK(!f.tree->GetDataNodeAtRow(0)->expanded);

        f.tree->ClearData();
        CHECK(f.tree->GetDataCache() == nullptr);
        CHECK_EQ(f.tree->GetRowCount(), 0);
        CHECK_EQ(static_cast<int>(f.root->GetChildCount()), 0);
    }

    void testSelection()
    {
        Fixture f;
        CHECK_EQ(f.tree->GetLastSelectedRow(), -1L);
        f.tree->SelectRow(2);
        CHECK(f.tree->IsRowSelected(2));
        CHECK_EQ(f.cb.selection, 1);
        f.tree->AddRowSelection(5);
        CHECK_EQ(f.tree->GetLastSelectedRow(), 5L);
        CHECK_EQ(static_cast<int>(f.tree->GetSelectedRows().size()), 2);
        CHECK_EQ(f.cb.selection, 2);
        f.tree->RemoveRowSelection(2);
        CHECK(!f.tree->IsRowSelected(2));
        CHECK_EQ(f.tree->GetLastSelectedRow(), 5L);
        f.tree->SelectRow(-1);
        CHECK_EQ(f.tree->GetLastSelectedRow(), -1L);
        f.tree->AddRowSelection(-3);                                              // negative rows are ignored
        CHECK_EQ(f.tree->GetLastSelectedRow(), -1L);
        CHECK_EQ(get(*f.tree, "SelectedRowCount"), std::string("0"));
        CHECK(f.tree->SetProperty(UILowerString("SelectedRow"), W("4")));
        CHECK_EQ(get(*f.tree, "SelectedRow"), std::string("4"));
        CHECK(!f.tree->SetProperty(UILowerString("SelectedRowCount"), W("4")));
        // a single selection mode replaces the selection
        f.tree->SetSelectionAllowedMultiRow(false);
        f.tree->AddRowSelection(1);
        f.tree->AddRowSelection(3);
        CHECK_EQ(static_cast<int>(f.tree->GetSelectedRows().size()), 1);
        CHECK_EQ(f.tree->GetLastSelectedRow(), 3L);
    }

    void testHitTest()
    {
        Fixture f;
        long row = -9;
        UITreeView::DataNode *n = nullptr;
        // y = 10 is inside the first row [1, 19)
        CHECK(f.tree->GetRowFromPoint(UIPoint(30, 10), row, &n));
        CHECK_EQ(row, 0L);
        CHECK(n && N(n->text) == "Alpha");
        // y = 0 is above the first row: nothing hit, the row stays -1, the result is still true (the point is inside the list)
        CHECK(f.tree->GetRowFromPoint(UIPoint(30, 0), row, &n));
        CHECK_EQ(row, -1L);
        // the last visible row (C, row number 5) spans [73, 91)
        CHECK(f.tree->GetRowFromPoint(UIPoint(30, 80), row, &n));
        CHECK_EQ(row, 5L);
        CHECK(n && N(n->text) == "Gamma");
        // below the rows: no row; above the widget height 100 the extent ends at 91: row -1
        CHECK(f.tree->GetRowFromPoint(UIPoint(30, 95), row, &n));
        CHECK_EQ(row, -1L);
        // a point below the widget's height reports false but still names the row: shrink the widget to 50 and ask for y = 60 (row B, index 3, spans [55, 73))
        f.tree->SetSize(UISize(200, 50));
        CHECK(!f.tree->GetRowFromPoint(UIPoint(30, 60), row, &n));
        CHECK_EQ(row, 3L);
        CHECK(n && N(n->text) == "Beta");
    }

    void testInput()
    {
        Fixture f;
        // a click on the navigation icon column of row A (depth 2 -> maxX = 1 * indentation 16, minX 0) toggles it
        CHECK(f.press(UIMessage::LeftMouseDown, 8, 10));
        CHECK(!f.tree->GetDataNodeAtRow(0)->expanded);
        CHECK_EQ(static_cast<int>(f.cb.toggled.size()), 1);
        CHECK_EQ(f.cb.toggled[0], 0);
        // a click to the right of the icons selects the row
        CHECK(f.press(UIMessage::LeftMouseDown, 40, 10));
        CHECK(f.tree->IsRowSelected(0));
        CHECK(f.tree->IsMouseDown());
        CHECK(!f.press(UIMessage::LeftMouseUp, 40, 10));
        CHECK(!f.tree->IsMouseDown());
        CHECK(f.tree->GetSelectionFinalized());
        // a double click on the row toggles it again (A is collapsed now: it opens)
        CHECK(f.press(UIMessage::LeftMouseDoubleClick, 40, 10));
        CHECK(f.tree->GetDataNodeAtRow(0)->expanded);
        CHECK_EQ(static_cast<int>(f.cb.toggled.size()), 2);
        // keyboard: Down moves the cursor row and the selection (the cursor starts at row 0)
        f.tree->SelectRow(0);
        CHECK(f.press(UIMessage::KeyDown, 0, 0, UIMessage::DownArrow));
        CHECK_EQ(f.tree->GetLastSelectedRow(), 1L);
        CHECK(!f.press(UIMessage::KeyDown, 0, 0, UIMessage::End));                 // End only moves the cursor (no selection change) to the last visible row: false
        CHECK_EQ(f.tree->GetMouseDownRow(), 5L);
        CHECK_EQ(f.tree->GetLastSelectedRow(), 1L);
        // Space toggles the node of the cursor row (row number 1 is A1 - a leaf -: the toggle just sets its flag)
        CHECK(f.press(UIMessage::Character, 0, 0, UIMessage::Space));
        // a click with control on a non selectable row does not select it
        f.tree->SelectRow(-1);
        const long before = f.tree->GetLastSelectedRow();
        CHECK(f.press(UIMessage::LeftMouseDown, 60, 1 + 2 * 18 + 5, 0, true));       // row 2 = A2 (Selectable false)
        CHECK_EQ(f.tree->GetLastSelectedRow(), before);
        CHECK(f.press(UIMessage::MouseWheel, 0, 0));
    }

    // ------------------------------------------------------------------------------------------------------------------------ the style
    void testStyle()
    {
        UITreeViewStyle *const s = new UITreeViewStyle;
        s->Attach(nullptr);
        CHECK_EQ(s->GetCellHeight(), 16L);
        CHECK_EQ(s->GetCellPadding().x, 2L);
        CHECK_EQ(s->GetCellPadding().y, 2L);
        CHECK_EQ(s->GetIndentation(), 16L);
        CHECK_EQ(get(*s, "CellHeight"), std::string("16"));
        CHECK_EQ(get(*s, "CellPadding"), std::string("2,2"));
        CHECK_EQ(get(*s, "GridColor"), std::string("#000000"));
        CHECK_EQ(get(*s, "SelectionColorBackground"), std::string("#FFFF88"));
        CHECK_EQ(get(*s, "SelectionColorRect"), std::string("#FF55CC"));
        CHECK_EQ(get(*s, "DefaultTextColor"), std::string("#FFFFFF"));
        CHECK_EQ(get(*s, "DefaultTextColorHighlight"), std::string("#AAFFFF"));
        CHECK_EQ(get(*s, "DefaultTextColorLowlight"), std::string("#AAAAAA"));
        CHECK_EQ(get(*s, "SelectionTextColor"), std::string("#00FFFF"));
        CHECK_EQ(get(*s, "SelectionTextColorHighlight"), std::string("#AAFFFF"));
        CHECK_EQ(get(*s, "SelectionTextColorLowlight"), std::string("#AAAAAA"));
        CHECK_EQ(get(*s, "ImageStyleCollapsed"), std::string("<none>"));
        CHECK(s->SetProperty(UILowerString("CellHeight"), W("20")));
        CHECK_EQ(s->GetCellHeight(), 20L);
        CHECK(!s->SetProperty(UILowerString("CellHeight"), W("abc")));
        CHECK_EQ(s->GetCellHeight(), 20L);
        CHECK(s->SetProperty(UILowerString("CellPadding"), W("3,4")));
        CHECK_EQ(s->GetCellPadding().y, 4L);
        CHECK(s->SetProperty(UILowerString("Indentation"), W("12")));
        CHECK_EQ(s->GetIndentation(), 12L);
        CHECK(s->SetProperty(UILowerString("GridColor"), W("#102030")));
        CHECK_EQ(get(*s, "GridColor"), std::string("#102030"));
        // sic: the original returns the "default" colours for a SELECTED row and the "selection" colours otherwise
        CHECK(s->GetDefaultTextColor(UITreeViewStyle::DTC_normal, true) == UIColor::white);
        CHECK(s->GetDefaultTextColor(UITreeViewStyle::DTC_normal, false) == UIColor::cyan);
        CHECK(s->GetDefaultTextColor(UITreeViewStyle::DTC_highlight, true) == UIColor(0xaa, 0xff, 0xff));
        CHECK(s->GetDefaultTextColor(UITreeViewStyle::DTC_lowlight, false) == UIColor(0xaa, 0xaa, 0xaa));
        CHECK_STR(s->GetTypeName(), "TreeViewStyle");
        CHECK(s->IsA(TUITreeViewStyle) && s->IsA(TUIWidgetStyle) && !s->IsA(TUITreeView));
        // the default image is square at min(indentation, cell height) and centred in the indentation x cell height box
        UIImage &image = s->GetDefaultImage(UITreeViewStyle::IST_collapsed);
        CHECK_EQ(image.GetSize().x, 12L);
        CHECK_EQ(image.GetSize().y, 12L);
        CHECK_EQ(image.GetLocation().x, 0L);
        CHECK_EQ(image.GetLocation().y, 4L);
        s->Detach(nullptr);

        UITreeView *const t = new UITreeView;
        t->Attach(nullptr);
        CHECK_STR(t->GetTypeName(), "TreeView");
        CHECK(t->IsA(TUITreeView) && t->IsA(TUIWidget) && !t->IsA(TUIList));
        CHECK_EQ(get(*t, "ShowIcon"), std::string("false"));
        CHECK_EQ(get(*t, "ShowNavigationIcons"), std::string("true"));
        CHECK_EQ(get(*t, "SelectionAllowedMultiRow"), std::string("true"));
        CHECK_EQ(get(*t, "ScrollWheelSelection"), std::string("false"));
        CHECK_EQ(get(*t, "SelectedRow"), std::string("-1"));
        CHECK_EQ(get(*t, "Style"), std::string("<none>"));
        CHECK(t->SetProperty(UILowerString("Style"), W("")));
        CHECK(t->SetProperty(UILowerString("ShowIcon"), W("true")));
        CHECK_EQ(get(*t, "ShowIcon"), std::string("true"));
        t->Detach(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ the deformers
    void tick(int n)
    {
        for (int i = 0; i < n; ++i)
            UIClock::gUIClock().Advance(1);
    }

    void testWave()
    {
        UIPage *const page = new UIPage;
        page->Attach(nullptr);
        page->SetSize(UISize(100, 50));
        UIDeformerWave *const wave = new UIDeformerWave;
        wave->Attach(nullptr);
        CHECK_STR(wave->GetTypeName(), "DeformerWave");
        CHECK(wave->IsA(TUIDeformerWave) && wave->IsA(TUIDeformer) && wave->IsA(TUIEffector) && !wave->IsA(TUIWidget));
        CHECK_EQ(get(*wave, "WaveStrength"), std::string("10.00,10.00"));
        CHECK_EQ(get(*wave, "WaveFrequency"), std::string("15.00,15.00"));
        CHECK_EQ(get(*wave, "WaveDuration"), std::string("3.00"));
        CHECK_EQ(get(*wave, "WaveSingleShot"), std::string("true"));
        CHECK(wave->GetTarget() == nullptr);

        wave->SetTarget(page);
        CHECK(wave->GetTarget() == page);
        CHECK(page->GetDeformer() == wave);
        CHECK_EQ(wave->GetOriginalSize().x, 100L);

        CanvasRef canvasRef(640, 480);
        UICanvas &canvas = *canvasRef.c;
        UIFloatPoint in(7.0f, 3.0f), out;
        // time 0 (t = 0: the start rate / strength): out = x + sin(pi/180 * x * 15) * 10; the deformer is still running
        CHECK(wave->Deform(canvas, &in, &out, 1));
        CHECK(nearly(out.x, static_cast<float>(7.0 + std::sin(3.14159265358979 / 180.0 * 7.0 * 15.0) * 10.0), 2e-3f));
        CHECK(nearly(out.y, static_cast<float>(3.0 + std::sin(3.14159265358979 / 180.0 * 3.0 * 15.0) * 10.0), 2e-3f));
        // one second (60 heartbeats): t = 1/3: rate 15 -> 10, strength 10 -> 6.6667, out = x + sin(pi/180 * (time + x) * rate) * strength
        tick(60);
        CHECK(nearly(wave->GetTime(), 1.0f, 2e-4f));
        CHECK(wave->Deform(canvas, &in, &out, 1));
        const double t = wave->GetTime() / 3.0, rate = 15.0 * (1 - t), strength = 10.0 * (1 - t);
        const double expectedX = 7.0 + std::sin(3.14159265358979 / 180.0 * (wave->GetTime() + 7.0) * rate) * strength;
        const double expectedY = 3.0 + std::sin(3.14159265358979 / 180.0 * (wave->GetTime() + 3.0) * rate) * strength;
        CHECK(nearly(out.x, static_cast<float>(expectedX), 2e-3f));
        CHECK(nearly(out.y, static_cast<float>(expectedY), 2e-3f));
        CHECK_EQ(static_cast<int>(wave->Effect(page)), static_cast<int>(UIEffector::Continue));
        // after the duration the single shot wave stops, releases the target and Deform reports finished
        tick(130);
        CHECK(!wave->Deform(canvas, &in, &out, 1));
        CHECK(nearly(out.x, 7.0f) && nearly(out.y, 3.0f));                          // past the duration the points are copied
        CHECK_EQ(static_cast<int>(wave->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK(wave->GetTarget() == nullptr);
        CHECK(page->GetDeformer() == nullptr);

        // the continuous mode: out = x + sin(pi/180 * (x * time) * rate) * strength
        CHECK(wave->SetProperty(UILowerString("WaveSingleShot"), W("false")));
        wave->SetTarget(page);
        tick(60);
        CHECK(wave->Deform(canvas, &in, &out, 1) == (wave->GetTime() < wave->GetDuration()));
        const double e2 = 7.0 + std::sin(3.14159265358979 / 180.0 * (7.0 * wave->GetTime()) * 15.0) * 10.0;
        CHECK(nearly(out.x, static_cast<float>(e2), 5e-3f));
        CHECK_EQ(static_cast<int>(wave->Effect(page)), static_cast<int>(UIEffector::Continue));   // never stops

        // the duration is only replaced while the old one is positive (sic), and always restarts the time
        CHECK(wave->SetProperty(UILowerString("WaveDuration"), W("5")));
        CHECK(nearly(wave->GetDuration(), 5.0f));
        CHECK(nearly(wave->GetTime(), 0.0f));
        wave->SetTarget(nullptr);
        wave->Detach(nullptr);
        page->Detach(nullptr);
    }

    void testHud()
    {
        UIDeformerHUD *const hud = new UIDeformerHUD;
        hud->Attach(nullptr);
        CHECK_STR(hud->GetTypeName(), "DeformerHUD");
        CHECK_EQ(get(*hud, "WarpScale"), std::string("10.00"));
        CHECK_EQ(get(*hud, "WarpShift"), std::string("0.00"));
        CHECK(hud->SetProperty(UILowerString("WarpShift"), W("-0.5")));
        CHECK_EQ(get(*hud, "WarpShift"), std::string("0.50"));                      // stored as an absolute value
        CHECK(hud->SetProperty(UILowerString("WarpShift"), W("0")));
        CanvasRef canvasRef(640, 480);
        UICanvas &canvas = *canvasRef.c;
        UIFloatPoint in[3] = { UIFloatPoint(0.0f, 100.0f), UIFloatPoint(320.0f, 100.0f), UIFloatPoint(640.0f, 100.0f) }, out[3];
        CHECK(hud->Deform(canvas, in, out, 3));
        // x = 0: xoffset = -0.5, fastSqrt(0.25) = 0.5 exactly -> +5; x = 320: fastSqrt(0) = 1.08e-19 -> +0; x = 640 -> +5
        CHECK(nearly(out[0].y, 105.0f));
        CHECK(nearly(out[1].y, 100.0f));
        CHECK(nearly(out[2].y, 105.0f));
        CHECK(nearly(out[0].x, 0.0f) && nearly(out[2].x, 640.0f));
        // a canvas that is at most 8 pixels wide leaves the output alone but still reports true
        CanvasRef narrowRef(8, 480);
        UICanvas &narrow = *narrowRef.c;
        UIFloatPoint untouched[1] = { UIFloatPoint(-1.0f, -2.0f) };
        CHECK(hud->Deform(narrow, in, untouched, 1));
        CHECK(untouched[0].x == -1.0f && untouched[0].y == -2.0f);
        hud->Detach(nullptr);
    }

    void testRotate()
    {
        UIPage *const page = new UIPage;
        page->Attach(nullptr);
        page->SetLocation(10, 20, false);
        page->SetSize(UISize(100, 50));
        UIDeformerRotate *const rot = new UIDeformerRotate;
        rot->Attach(nullptr);
        CHECK_STR(rot->GetTypeName(), "DeformerRotate");
        CHECK_EQ(get(*rot, "DurationInSeconds"), std::string("0.50"));
        CHECK_EQ(get(*rot, "RotateStopDegrees"), std::string("360.00"));
        CHECK_EQ(get(*rot, "FromTheCenter"), std::string("true"));
        CHECK_EQ(get(*rot, "SlideIn"), std::string("false"));
        rot->SetTarget(page);
        CanvasRef canvasRef(640, 480);
        UICanvas &canvas = *canvasRef.c;
        // time 0: the effect triggers at once (no start delay); the rotation is at its start angle 4.71 rad
        // the centre of the world rect (10,20)-(110,70) is the focus (60, 45): a point on the focus stays, a point 50 to the right goes round by 4.71 - atan2(-50, 0)
        UIFloatPoint in[2] = { UIFloatPoint(60.0f, 45.0f), UIFloatPoint(110.0f, 45.0f) }, out[2];
        CHECK(!rot->Deform(canvas, in, out, 2));                                      // returns "not triggered": false once the effect runs
        CHECK(rot->GetTriggerEffect());
        CHECK(nearly(out[0].x, 60.0f) && nearly(out[0].y, 45.0f));
        const double angle = 4.71 + 1.5707963267948966;
        CHECK(nearly(out[1].x, static_cast<float>(50.0 * std::cos(angle) + 60.0), 5e-3f));
        CHECK(nearly(out[1].y, static_cast<float>(50.0 * std::sin(angle) + 45.0), 5e-3f));
        CHECK(!rot->GetTimerDirty());
        // the deformed scale follows the rotated corners of the rect: (max - min) / size on both axes
        {
            const double rotation = 4.71;
            const double fx = 60.0, fy = 45.0;
            const double minOffsetX = fx - 10.0, minOffsetY = fy - 20.0, maxOffsetX = fx - 110.0, maxOffsetY = fy - 70.0;
            const double dMin = std::sqrt(minOffsetY * minOffsetY + minOffsetX * minOffsetX), aMin = rotation - std::atan2(minOffsetX, minOffsetY);
            const double dMax = std::sqrt(maxOffsetY * maxOffsetY + maxOffsetX * maxOffsetX), aMax = rotation - std::atan2(maxOffsetX, maxOffsetY);
            const double minX = dMin * std::cos(aMin) + fx, minY = dMin * std::sin(aMin) + fy, maxX = dMax * std::cos(aMax) + fx, maxY = dMax * std::sin(aMax) + fy;
            const UIFloatPoint scale = rot->GetDeformedScale();
            CHECK(nearly(scale.x, static_cast<float>((maxX - minX) / 100.0), 5e-3f));
            CHECK(nearly(scale.y, static_cast<float>((maxY - minY) / 50.0), 5e-3f));
        }
        // slide in: at t = 0 the point is at the focus, at the end (time >= total) the input comes out unchanged
        CHECK(rot->SetProperty(UILowerString("SlideIn"), W("true")));
        rot->SetTarget(nullptr);
        rot->SetTarget(page);
        CHECK(!rot->Deform(canvas, in, out, 2));
        CHECK(nearly(out[1].x, 60.0f) && nearly(out[1].y, 45.0f));
        tick(40);                                                                     // 40 * 0.03 s = 1.2 s >= 0.5 s total
        CHECK(!rot->Deform(canvas, in, out, 2));
        CHECK(nearly(out[1].x, 110.0f) && nearly(out[1].y, 45.0f));
        // stop-and-hold (the default) never stops the effector; without it the effector stops at the end and releases the target
        CHECK_EQ(static_cast<int>(rot->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(rot->SetProperty(UILowerString("RotateStopThenHold"), W("false")));
        CHECK_EQ(static_cast<int>(rot->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK(rot->GetTarget() == nullptr);
        rot->Detach(nullptr);
        page->Detach(nullptr);
    }

    // a deformer is an effector object, not a widget: it can never take the keyboard focus (the GroundHUD deformerWave problem)
    void testFocus()
    {
        UILoader loader;
        UILoader::UIObjectList tops;
        CHECK(loader.LoadFromString("<Page Name=\"root\" Size=\"100,100\"><Button Name=\"b1\" Size=\"10,10\"/><DeformerWave Name=\"deformerWave\"/>"
                                    "<Textbox Name=\"t1\" Size=\"10,10\" Location=\"0,20\"/></Page>", tops));
        CHECK_EQ(static_cast<int>(tops.size()), 1);
        if (tops.empty())
            return;
        UIPage *const root = static_cast<UIPage *>(tops.front());
        UIBaseObject *const object = root->GetChild("deformerWave");
        CHECK(object != nullptr);
        if (!object)
            return;
        CHECK_STR(object->GetTypeName(), "DeformerWave");
        CHECK(object->IsA(TUIDeformerWave));
        CHECK(!object->IsA(TUIWidget));
        CHECK(dynamic_cast<UIUnknown *>(object) == nullptr);
        // walking the focus through the page never selects the deformer: only widgets can be the focused leaf
        for (int i = 0; i < 12; ++i)
        {
            root->MoveKeyboardFocus((i & 1) == 0);
            UIWidget *const focused = root->GetFocusedLeafWidget();
            CHECK(focused == nullptr || static_cast<UIBaseObject *>(focused) != object);
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    UIManager::SetTimeSource([]() { return 0ul; });   // the UI clock registers with the UI manager, which needs a time base
    UIDataLoaders::registerAll();
    struct Section { const char *name; void (*run)(); };
    const Section sections[] = { { "data nodes", testDataNodes }, { "tree rows", testTreeRows }, { "selection", testSelection }, { "hit test", testHitTest },
                                 { "input", testInput }, { "style", testStyle }, { "wave", testWave }, { "hud", testHud }, { "rotate", testRotate }, { "focus", testFocus } };
    for (size_t i = 0; i < sizeof(sections) / sizeof(sections[0]); ++i)
    {
        const int before = TestHarness::failures();
        sections[i].run();
        std::printf("%-12s %s\n", sections[i].name, TestHarness::failures() == before ? "ok" : "FAILED");
    }
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
