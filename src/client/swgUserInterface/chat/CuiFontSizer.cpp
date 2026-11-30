// CuiFontSizer.cpp -- see CuiFontSizer.h.
#include "CuiFontSizer.h"

#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

const UILowerString &CuiFontSizer::Properties::FontIndex() { static const UILowerString p("FontIndex"); return p; }
const UILowerString &CuiFontSizer::Properties::FontSize() { static const UILowerString p("FontSize"); return p; }

CuiFontSizer::CuiFontSizer(UIPage &page)
: CuiMediator("CuiFontSizer", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_slider(nullptr),
  m_textSample(nullptr),
  m_target(nullptr),
  m_sizes(),
  m_prefix(),
  m_index(0),
  m_size(0)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUISliderbar, m_slider, "slider", false);
    getCodeDataObject(TUIText, m_textSample, "textSample", false);
    setState(MS_closeable);                                                            // +0x1c |= 4
}

CuiFontSizer::~CuiFontSizer()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_slider = nullptr;
    m_textSample = nullptr;
    clear();
}

CuiFontSizer *CuiFontSizer::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.FontSizer");
    if (!dupe)
        return nullptr;
    return new CuiFontSizer(*dupe);                                                    // operator new(0xb4)
}

void CuiFontSizer::performActivate()
{
    m_buttonOk->AddCallback(this);
    m_buttonCancel->AddCallback(this);
    m_slider->AddCallback(this);
    updateSample();
}

void CuiFontSizer::performDeactivate()
{
    m_buttonOk->RemoveCallback(this);
    m_buttonCancel->RemoveCallback(this);
    m_slider->RemoveCallback(this);
}

// Ok applies the size; both buttons close the dialog
void CuiFontSizer::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        apply();
    closeThroughWorkspace();
}

void CuiFontSizer::OnSliderbarChanged(UIWidget *context)
{
    if (context == m_slider)
        updateSample();
}

void CuiFontSizer::clear()
{
    if (m_target)
    {
        m_target->Detach(nullptr);                                                     // vtable +0x14 (0)
        m_target = nullptr;
    }
    m_sizes.clear();
    m_prefix.clear();
}

void CuiFontSizer::setTarget(UIText *target, const IntVector &sizes)
{
    target->Attach(nullptr);                                                           // vtable +0x10 (0)
    clear();
    m_target = target;                                                                 // +0x98
    m_sizes = sizes;                                                                   // +0x9c
    m_slider->SetLowerLimit(0, true);
    if (!m_sizes.empty())
        m_slider->SetUpperLimit(static_cast<long>(m_sizes.size()) - 1, true);
    m_slider->SetEnabled(!m_sizes.empty());
    int index = 0;
    if (getFontPrefix(*target, m_sizes, m_prefix, index))
    {
        m_slider->SetValue(index, false);
        updateSample();
    }
}

bool CuiFontSizer::getFontPrefix(const UIText &text, const IntVector &sizes, std::string &prefix, int &index)
{
    UITextStyle *const style = text.GetTextStyle();                                    // +0x104
    if (!style)
        return false;
    prefix = style->GetFullPath();
    if (prefix.empty())
        return false;
    const std::string::size_type underscore = prefix.rfind('_');                       // the reverse find of '_'
    if (underscore == std::string::npos)
        return false;
    const std::string sizeText = prefix.substr(underscore + 1);
    prefix = prefix.substr(0, underscore);
    const int size = std::atoi(sizeText.c_str());
    const IntVector::const_iterator it = std::lower_bound(sizes.begin(), sizes.end(), size);
    if (it == sizes.end())
    {
        Warning("Bad vector");
        return false;
    }
    index = static_cast<int>(it - sizes.begin());
    return true;
}

UITextStyle *CuiFontSizer::findTextStyle(const UIText &text, const IntVector &sizes, const std::string &prefixIn, int index, int &size)
{
    std::string prefix(prefixIn);
    if (prefix.empty())
    {
        int unusedIndex = 0;
        if (!getFontPrefix(text, sizes, prefix, unusedIndex))
        {
            Warning("could not construct font prefix");
            return nullptr;
        }
    }
    if (index < 0 || index >= static_cast<int>(sizes.size()))                         // &sizes[index] == end
    {
        Warning("bad vector");
        return nullptr;
    }
    size = sizes[static_cast<size_t>(index)];
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%d", size);                                 // _itoa (radix 10)
    const std::string name = prefix + '_' + buffer;
    return UITextStyleManager::GetInstance().GetTextStyle(UINarrowString(name));
}

// the sample shows the size the slider points at
void CuiFontSizer::updateSample()
{
    m_index = static_cast<int>(m_slider->GetValue());                                  // slider +0x164 -> +0xac
    m_textSample->SetTextStyle(findTextStyle(*m_textSample, m_sizes, m_prefix, m_index, m_size));
}

void CuiFontSizer::apply()
{
    if (!m_target)
        return;
    m_target->SetTextStyle(m_textSample->GetTextStyle());                              // the sample's +0x104
    m_target->SetPropertyInteger(Properties::FontSize(), m_size);
    m_target->SetPropertyInteger(Properties::FontIndex(), m_index);
}
