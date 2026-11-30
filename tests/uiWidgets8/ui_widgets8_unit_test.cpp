// ui_widgets8_unit_test -- hand-derived expectations for the widgets (type ids and names read from the original's IsA / GetTypeName code).
#include "TestHarness.h"

#include "UIComboBox.h"
#include "UIListbox.h"
#include "UIListboxStyle.h"
#include "UIPage.h"
#include "UIScrollbar.h"
#include "UISliderbar.h"
#include "UISliderbarStyle.h"
#include "UITable.h"
#include "UITableHeader.h"
#include "UITemplate.h"

#include <string>

int main()
{
    UITable *t = new UITable;
    CHECK_EQ(std::string(t->GetTypeName()), std::string("Table"));
    CHECK(t->IsA(TUITable));
    CHECK(!t->IsA(TUIListbox));
    UITableHeader *h = new UITableHeader;
    CHECK(h->IsA(TUITableHeader));
    CHECK(h->IsA(TUIPage));
    UIScrollbar *s = new UIScrollbar;
    CHECK(s->IsA(TUIScrollbar) && s->IsA(TUISliderbase));
    UISliderbar *b = new UISliderbar;
    CHECK(b->IsA(TUISliderbar) && b->IsA(TUISliderbase));
    UISliderbarStyle *ss = new UISliderbarStyle;
    CHECK(ss->IsA(TUISliderbarStyle));
    UIComboBox *cb = new UIComboBox;
    CHECK(cb->IsA(TUIComboBox));
    UIListbox *lb = new UIListbox;
    CHECK(lb->IsA(TUIListbox));
    UIListboxStyle *ls = new UIListboxStyle;
    CHECK(ls->IsA(TUIListboxStyle));
    UITemplate *tp = new UITemplate;
    CHECK(tp->IsA(TUITemplate));

    UIBaseObject *c = lb->Clone();
    CHECK_EQ(std::string(c->GetTypeName()), std::string("Listbox"));
    return TestHarness::failures() ? 1 : 0;
}
