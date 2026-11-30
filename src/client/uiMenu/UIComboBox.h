// UIComboBox.h -- the combo box: a text box showing the selected row of a data source, a drop-down button, and (while open) a transient pop-up page holding a UIList
// of the rows and, when they do not fit, a scroll bar.
#ifndef SWG_CLIENT_UIMENU_UICOMBOBOX_H
#define SWG_CLIENT_UIMENU_UICOMBOBOX_H

#include "UIEventCallback.h"
#include "UIPage.h"

class UIButton;
class UIButtonStyle;
class UIData;
class UIDataSource;
class UIList;
class UIListStyle;
class UIScrollbar;
class UISliderbarStyle;
class UITextbox;
class UITextboxStyle;

class UIComboBox : public UIPage, public UIEventCallback
{
public:
    static const char *const TypeName;   // "ComboBox"

    struct PropertyName
    {
        static const UILowerString ButtonMargin, ButtonStyle, ButtonWidth, DataSource, DropDownHeight, Editable, ListMargin, ListStyle, ScrollbarMargin, ScrollbarStyle,
            ScrollbarWidth, SelectedIndex, SelectedItem, SelectedText, TextboxMargin, TextboxStyle;
    };

    UIComboBox();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool AddChild(UIBaseObject *);
    virtual bool InsertChildBefore(UIBaseObject *childToAdd, const UIBaseObject *childToPrecede);
    virtual bool InsertChildAfter(UIBaseObject *childToAdd, const UIBaseObject *childToSucceed);
    virtual void Link();
    virtual void Pack();
    virtual void Clear();

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnHide(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void SetButtonStyle(UIButtonStyle *style);
    void SetTextboxStyle(UITextboxStyle *style);
    void SetListStyle(UIListStyle *style);
    void SetScrollbarStyle(UISliderbarStyle *style);
    void SetDataSource(UIDataSource *ds);
    void SetButtonWidth(long width);
    void SetTextboxMargin(const UIRect &rect);
    void SetButtonMargin(const UIRect &rect);
    void SetListMargin(const UIRect &rect);
    void SetScrollbarMargin(const UIRect &rect);

    void PerformPopup();
    long GetSelectedIndex() const { return mSelectedIndex; }
    void SetSelectedIndex(long index, bool updateValue = true);
    UIData *GetDataAtIndex(long index) const;
    UIDataSource *GetDataSource() const { return mDataSource; }

    UIData *AddItem(const UIString &localizedString, const UINarrowString &name);
    int GetItemCount() const;
    bool GetIndexLocalText(int index, UIString &localText) const;
    bool GetIndexName(int index, UINarrowString &name) const;
    void GetSelectedIndexLocalText(UIString &localText) const;
    void GetSelectedIndexName(UINarrowString &name) const;

    // state read-outs for the tests
    UIButton *GetButton() const { return mButton; }
    UITextbox *GetTextbox() const { return mTextbox; }
    UIList *GetList() const { return mList; }
    UIPage *GetPopupPage() const { return mPopupPage; }
    UIScrollbar *GetScroll() const { return mScroll; }
    bool IsEditable() const { return mEditable; }
    bool IsMouseDown() const { return mMouseIsDown; }
    long GetDropDownHeight() const { return mDropDownHeight; }
    long GetScrollbarWidth() const { return mScrollbarWidth; }
    const UIRect &GetTextboxMargin() const { return mTextboxMargin; }
    const UIRect &GetButtonMargin() const { return mButtonMargin; }
    const UIRect &GetListMargin() const { return mListMargin; }
    const UIRect &GetScrollbarMargin() const { return mScrollbarMargin; }

protected:
    virtual ~UIComboBox();

private:
    UIComboBox(const UIComboBox &);
    UIComboBox &operator=(const UIComboBox &);

    void UpdateValue();
    void UpdateLayout();

    UIScrollbar *mScroll;
    UIButton *mButton;
    UITextbox *mTextbox;
    UIList *mList;
    UIPage *mPopupPage;
    UIButtonStyle *mButtonStyle;
    UITextboxStyle *mTextboxStyle;
    UIListStyle *mListStyle;
    UISliderbarStyle *mScrollbarStyle;
    UIDataSource *mDataSource;
    bool mEditable;
    bool mMouseIsDown;
    long mDropDownHeight;
    long mSelectedIndex;
    UIRect mTextboxMargin;
    UIRect mButtonMargin;
    UIRect mListMargin;
    UIRect mScrollbarMargin;
    long mScrollbarWidth;
};

#endif
