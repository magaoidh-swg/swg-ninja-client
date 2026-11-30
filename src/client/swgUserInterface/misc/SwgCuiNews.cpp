// SwgCuiNews.cpp -- see SwgCuiNews.h.
#include "SwgCuiNews.h"

#include "UIButton.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"

SwgCuiNews::SwgCuiNews(UIPage &page)
: CuiMediator("SwgCuiNews", page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_buttonIntro(nullptr),
  m_text(nullptr),
  m_image(nullptr)
{
    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);       // the Fatal "Unable to find CodeData object" of getCodeDataObject
    getCodeDataObject(TUIButton, m_buttonIntro, "buttonIntro", false);
    getCodeDataObject(TUIText, m_text, "text", false);                     // type 0x23
    getCodeDataObject(TUIImage, m_image, "image", false);
}

SwgCuiNews::~SwgCuiNews()
{
    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_buttonIntro = nullptr;
    m_text = nullptr;
    m_image = nullptr;
}

void SwgCuiNews::performActivate()
{
    m_buttonBack->AddCallback(this);
    m_buttonNext->AddCallback(this);
    m_buttonIntro->AddCallback(this);
}

void SwgCuiNews::performDeactivate()
{
    m_buttonBack->RemoveCallback(this);
    m_buttonNext->RemoveCallback(this);
    m_buttonIntro->RemoveCallback(this);
}
