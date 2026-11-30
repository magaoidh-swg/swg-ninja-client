// SwgCuiNews.h -- the "News" page of the start-up flow: three buttons (back, next, intro), a text and an image that the page's data fills.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUINEWS_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUINEWS_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIImage;
class UIPage;
class UIText;

class SwgCuiNews : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiNews(UIPage &page);

    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonIntro() const { return m_buttonIntro; }
    UIText *getText() const { return m_text; }
    UIImage *getImage() const { return m_image; }

protected:
    virtual ~SwgCuiNews();
    virtual void performActivate();                     // the three buttons get this mediator as their callback
    virtual void performDeactivate();

private:
    SwgCuiNews();
    SwgCuiNews(const SwgCuiNews &);
    SwgCuiNews &operator=(const SwgCuiNews &);

    UIButton *m_buttonBack;                             // +0x88  "buttonBack"
    UIButton *m_buttonNext;                             // +0x8c  "buttonNext"
    UIButton *m_buttonIntro;                            // +0x90  "buttonIntro"
    UIText *m_text;                                     // +0x94  "text"
    UIImage *m_image;                                   // +0x98  "image"
};

#endif
