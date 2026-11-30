// CuiFontSizer.h -- the font size dialog of the chat window's popup menu ("font": page /pda.FontSizer): a slider over the chat font sizes, a sample text in the size the slider
// points at, Ok (the target text takes the sample's style and remembers the size) and Cancel; and the two static helpers the chat window uses to step its output size:
// the font prefix of a text's current style and the style of a prefix in a given size.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUIFONTSIZER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUIFONTSIZER_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>
#include <vector>

class UIButton;
class UILowerString;
class UISliderbar;
class UIText;
class UITextStyle;

class CuiFontSizer : public CuiMediator, public UIEventCallback
{
public:
    typedef std::vector<int> IntVector;

    struct Properties
    {
        static const UILowerString &FontIndex();                                   // "FontIndex"
        static const UILowerString &FontSize();                                    // "FontSize"
    };

    explicit CuiFontSizer(UIPage &page);
    static CuiFontSizer *createInto(UIPage &parent);                               // a duplicate of "/pda.FontSizer"

    void setTarget(UIText *target, const IntVector &sizes);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);

    // the path of `text`'s style split at its last '_' into the prefix (before) and the size (after); `index` is the lower bound of that size in `sizes`.
    // False when the text has no style, the path has no '_' or the size is past the last size.
    static bool getFontPrefix(const UIText &text, const IntVector &sizes, std::string &prefix, int &index);
    // the style "<prefix>_<sizes[index]>" (an empty prefix is taken from `text` first); `size` receives sizes[index].  Null (with a warning) when there is no prefix
    // or `index` is past the end.
    static UITextStyle *findTextStyle(const UIText &text, const IntVector &sizes, const std::string &prefix, int index, int &size);

    // ---- test support -----------------------------------------------------------------------------------------------------------------------------------------
    UIText *getTarget() const { return m_target; }
    UISliderbar *getSlider() const { return m_slider; }
    UIText *getTextSample() const { return m_textSample; }
    int getIndex() const { return m_index; }
    int getSize() const { return m_size; }
    const std::string &getPrefix() const { return m_prefix; }

protected:
    virtual ~CuiFontSizer();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiFontSizer(const CuiFontSizer &);
    CuiFontSizer &operator=(const CuiFontSizer &);

    void clear();
    void updateSample();
    void apply();

    UIButton *m_buttonOk;                                                          // +88
    UIButton *m_buttonCancel;                                                      // +8c
    UISliderbar *m_slider;                                                         // +90
    UIText *m_textSample;                                                          // +94
    UIText *m_target;                                                              // +98
    IntVector m_sizes;                                                             // +9c
    std::string m_prefix;                                                          // +a0
    int m_index;                                                                   // +ac
    int m_size;                                                                    // +b0
};

#endif
