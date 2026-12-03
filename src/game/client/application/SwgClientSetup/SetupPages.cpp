// SetupPages.cpp -- see SetupPages.h. Members named after the original's DDX variables; updateData(save) is the page's DoDataExchange.
#include "SetupPages.h"

#include "ClientRegistry.h"
#include "HardwareInfo.h"
#include "Options.h"
#include "SetupDialogs.h"
#include "SetupStrings.h"
#include "SetupText.h"
#include "resource.h"
#ifdef SWG_SETUP_VULKAN_CHOICE
#include "RendererChoice.h"
#include "VisualQuality.h"
#endif

#include <commctrl.h>
#include <cwchar>

namespace
{
    using SetupStrings::load;
    using SetupText::format;

    LRESULT send(HWND dialog, int id, UINT message, WPARAM wParam = 0, LPARAM lParam = 0)
    {
        return SendDlgItemMessageW(dialog, id, message, wParam, lParam);
    }

    int addString(HWND dialog, int id, const wchar_t *text)
    {
        return static_cast<int>(send(dialog, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text)));
    }

    int getCurSel(HWND dialog, int id)
    {
        return static_cast<int>(send(dialog, id, CB_GETCURSEL));
    }

    void setCurSel(HWND dialog, int id, int index)
    {
        send(dialog, id, CB_SETCURSEL, static_cast<WPARAM>(index));
    }

    bool getCheck(HWND dialog, int id)
    {
        return send(dialog, id, BM_GETCHECK) != 0;
    }

    void setCheck(HWND dialog, int id, bool checked)
    {
        send(dialog, id, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED);
    }

    void enable(HWND dialog, int id, bool enabled)
    {
        EnableWindow(GetDlgItem(dialog, id), enabled ? TRUE : FALSE);
    }

    // DDX_Check
    void ddxCheck(HWND dialog, bool save, int id, int &value)
    {
        if (save)
            value = static_cast<int>(send(dialog, id, BM_GETCHECK));
        else
            send(dialog, id, BM_SETCHECK, static_cast<WPARAM>(value));
    }

    // DDX_Text (only ever used in the save direction for labels)
    void ddxText(HWND dialog, bool save, int id, const std::wstring &value)
    {
        if (!save)
            SetDlgItemTextW(dialog, id, value.c_str());
    }

#ifdef SWG_SETUP_VULKAN_CHOICE
    // x64 only: controls made at run time in dialog units (the templates are the original's and stay as they are)
    RECT unitsToPixels(HWND dialog, int x, int y, int w, int h)
    {
        RECT r = { x, y, x + w, y + h };
        MapDialogRect(dialog, &r);
        return r;
    }

    HWND createChild(HWND dialog, int id, const wchar_t *windowClass, const wchar_t *text, DWORD style, int x, int y, int w, int h)
    {
        const RECT r = unitsToPixels(dialog, x, y, w, h);
        const HWND control = CreateWindowExW(0, windowClass, text, WS_CHILD | WS_VISIBLE | style, r.left, r.top, r.right - r.left, r.bottom - r.top, dialog,
                                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (control)
            SendMessageW(control, WM_SETFONT, SendMessageW(dialog, WM_GETFONT, 0, 0), FALSE);
        return control;
    }

    void moveControl(HWND dialog, int id, int x, int y, int w, int h)
    {
        const RECT r = unitsToPixels(dialog, x, y, w, h);
        SetWindowPos(GetDlgItem(dialog, id), nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
    }
#endif
}

bool SetupPage::createPage(HWND parent)
{
    if (!createModeless(parent))
        return false;
    // the page templates are WS_CHILD | WS_DISABLED | WS_CAPTION (property-page style); the sheet strips caption and disabled state
    LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
    style &= ~static_cast<LONG_PTR>(WS_CAPTION | WS_DISABLED | WS_POPUP);
    style |= WS_CHILD | WS_TABSTOP;
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE) | WS_EX_CONTROLPARENT);
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    return true;
}

// =======================================================================================================================================
// PageInformation

PageInformation::PageInformation() : SetupPage(IDD_PAGE_INFORMATION)
{
}

BOOL PageInformation::onInitDialog()
{
#ifdef SWG_SETUP_VULKAN_CHOICE
    // x64 only: the Vulkan device, API and driver below the Direct3D 9 / system rows.  The Copy button moves up next to the DirectX / TrackIR rows
    // (their values are short) to make room for the two rows; the page's other controls stay where the original put them.
    moveControl(m_hwnd, IDC_STATIC_DIRECTX, 88, 140, 58, 8);
    moveControl(m_hwnd, IDC_STATIC_TRACKIR, 88, 151, 58, 8);
    moveControl(m_hwnd, IDC_BUTTON_COPY, 150, 143, 60, 14);
    createChild(m_hwnd, IDC_LABEL_VULKAN_DEVICE, L"STATIC", L"Vulkan Driver", SS_RIGHT, 10, 165, 69, 8);
    createChild(m_hwnd, IDC_STATIC_VULKAN_DEVICE, L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 88, 165, 120, 8);
    createChild(m_hwnd, IDC_LABEL_VULKAN_VERSION, L"STATIC", L"DXVK Library", SS_RIGHT, 10, 176, 69, 8);
    createChild(m_hwnd, IDC_STATIC_VULKAN_VERSION, L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 88, 176, 120, 8);
#endif
    update();
    return TRUE;
}

void PageInformation::onSetActive()
{
    update();
}

// values and labels; DoDataExchange
void PageInformation::update()
{
    namespace HW = HardwareInfo;
    const HWND d = m_hwnd;
    const std::wstring mb = load(74);
    const std::wstring mhz = load(75);
    const std::wstring unknown = load(1185);
    ddxText(d, false, IDC_STATIC_MEMORY, format(L"%i %s", HW::getPhysicalMemorySize(), mb.c_str()));
    ddxText(d, false, IDC_STATIC_PROCESSORS, format(L"%i physical, %i logical", HW::getNumberOfPhysicalProcessors(), HW::getNumberOfLogicalProcessors()));
    ddxText(d, false, IDC_STATIC_OS, HW::getOperatingSystem());
    ddxText(d, false, IDC_STATIC_VIDEO_MEMORY, format(L"%i %s", HW::getVideoMemorySize(), mb.c_str()));
    ddxText(d, false, IDC_STATIC_PIXEL_SHADER,
            HW::getPixelShaderMajorVersion() == 0 ? load(91) : format(L"%i.%i", HW::getPixelShaderMajorVersion(), HW::getPixelShaderMinorVersion()));
    ddxText(d, false, IDC_STATIC_VERTEX_SHADER,
            HW::getVertexShaderMajorVersion() == 0 ? load(91) : format(L"%i.%i", HW::getVertexShaderMajorVersion(), HW::getVertexShaderMinorVersion()));
    ddxText(d, false, IDC_STATIC_VIDEO_DESCRIPTION, HW::getVideoDescription());
    ddxText(d, false, IDC_STATIC_DRIVER_VERSION, HW::getVideoDriverVersionString());
    ddxText(d, false, IDC_STATIC_VIDEO_IDENTIFIER,
            format(L"0x%04X[v], 0x%04X[d]", static_cast<unsigned>(HW::getVideoVendorId()), static_cast<unsigned>(HW::getVideoDeviceId())));
    ddxText(d, false, IDC_STATIC_CPU_IDENTIFIER, HW::getCpuIdentifier());
    ddxText(d, false, IDC_STATIC_CPU_SPEED, HW::getCpuSpeed() > 0 ? format(L"%i %s", HW::getCpuSpeed(), mhz.c_str()) : format(L"%s %s", unknown.c_str(), mhz.c_str()));
    ddxText(d, false, IDC_STATIC_CPU_VENDOR, HW::getCpuVendor());
    ddxText(d, false, IDC_STATIC_DIRECTX, HW::getDirectXVersion());
    ddxText(d, false, IDC_STATIC_TRACKIR, HW::getTrackIRVersionString());
    ddxText(d, false, IDC_LABEL_PROCESSORS, load(1002));
    ddxText(d, false, IDC_LABEL_CPU_IDENTIFIER, load(1004));
    ddxText(d, false, IDC_LABEL_CPU_SPEED, load(11));
    ddxText(d, false, IDC_LABEL_CPU_VENDOR, load(12));
    ddxText(d, false, IDC_LABEL_MEMORY, load(13));
    ddxText(d, false, IDC_LABEL_VIDEO_DESCRIPTION, load(14));
    ddxText(d, false, IDC_LABEL_VIDEO_IDENTIFIER, load(15));
    ddxText(d, false, IDC_LABEL_DRIVER_VERSION, load(16));
    ddxText(d, false, IDC_LABEL_VIDEO_MEMORY, load(17));
    ddxText(d, false, IDC_LABEL_VERTEX_SHADER, load(18));
    ddxText(d, false, IDC_LABEL_PIXEL_SHADER, load(19));
    ddxText(d, false, IDC_LABEL_OS, load(20));
    ddxText(d, false, IDC_LBL_DIRECTXVERSION, load(63));
    ddxText(d, false, IDC_LBL_TRACKIRVERSION, load(65));
    ddxText(d, false, IDC_BUTTON_COPY, load(89));
#ifdef SWG_SETUP_VULKAN_CHOICE
    ddxText(d, false, IDC_STATIC_VULKAN_DEVICE, RendererChoice::loaderRowText(RendererChoice::get()));
    ddxText(d, false, IDC_STATIC_VULKAN_VERSION, RendererChoice::libraryRowText(RendererChoice::get()));
#endif
}

bool PageInformation::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_COPY && code == BN_CLICKED)
    {
        onCopyToClipboard();
        return true;
    }
    return SetupPage::onCommand(id, code, control);
}

void PageInformation::onCopyToClipboard()
{
    const std::wstring text = HardwareInfo::getHardwareInformationText() + Options::getUserInformationText();
    SetupUi::copyTextToClipboard(text.c_str());
}

// =======================================================================================================================================
// PageGraphics

namespace
{
    struct GraphicsChecks
    {
        int windowed = 0;           // +0x174 IDC_CHECK_WINDOWED
        int borderless = 0;         // +0x178 IDC_CHECK_BORDERLESS
        int bump = 0;               // +0x17C IDC_CHECK_DISABLE_BUMP
        int hardwareCursor = 0;     // +0x1D4 IDC_CHECK_DISABLE_HW_CURSOR
        int lowTextures = 0;        // +0x22C
        int lowNormalMaps = 0;      // +0x230
        int multiPass = 0;          // +0x234
        int tearing = 0;            // +0x238
        int fastCursor = 0;         // +0x23C
        int safeRenderer = 0;       // +0x240
    };
    GraphicsChecks s_graphics;      // one page instance per program run

    void graphicsDataExchange(HWND d, bool save)
    {
        if (!save)
        {
            SetDlgItemTextW(d, IDC_LABEL_RESOLUTION, load(21).c_str());
            SetDlgItemTextW(d, IDC_LABEL_SHADER, load(22).c_str());
            SetDlgItemTextW(d, IDC_CHECK_WINDOWED, load(23).c_str());
            SetDlgItemTextW(d, IDC_CHECK_BORDERLESS, load(24).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_BUMP, load(25).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_HW_CURSOR, load(26).c_str());
            SetDlgItemTextW(d, IDC_CHECK_LOW_DETAIL_TEXTURES, load(27).c_str());
            SetDlgItemTextW(d, IDC_CHECK_LOW_DETAIL_NORMAL_MAPS, load(28).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_MULTIPASS, load(29).c_str());
            SetDlgItemTextW(d, IDC_CHECK_ALLOW_TEARING, load(30).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_FAST_CURSOR, load(31).c_str());
            SetDlgItemTextW(d, IDC_CHECK_SAFE_RENDERER, load(32).c_str());
        }
        ddxCheck(d, save, IDC_CHECK_WINDOWED, s_graphics.windowed);
        ddxCheck(d, save, IDC_CHECK_BORDERLESS, s_graphics.borderless);
        ddxCheck(d, save, IDC_CHECK_DISABLE_BUMP, s_graphics.bump);
        ddxCheck(d, save, IDC_CHECK_DISABLE_HW_CURSOR, s_graphics.hardwareCursor);
        ddxCheck(d, save, IDC_CHECK_LOW_DETAIL_TEXTURES, s_graphics.lowTextures);
        ddxCheck(d, save, IDC_CHECK_LOW_DETAIL_NORMAL_MAPS, s_graphics.lowNormalMaps);
        ddxCheck(d, save, IDC_CHECK_DISABLE_MULTIPASS, s_graphics.multiPass);
        ddxCheck(d, save, IDC_CHECK_ALLOW_TEARING, s_graphics.tearing);
        ddxCheck(d, save, IDC_CHECK_DISABLE_FAST_CURSOR, s_graphics.fastCursor);
        ddxCheck(d, save, IDC_CHECK_SAFE_RENDERER, s_graphics.safeRenderer);
    }

    // shader combo item data (CB_SETITEMDATA): -1 optimal, 20 = 2.0, 14 = 1.4, 11 = 1.1, 0 = disabled
    int addShaderItem(HWND d, unsigned stringId, LPARAM data)
    {
        const int index = addString(d, IDC_COMBO_SHADER, load(stringId).c_str());
        send(d, IDC_COMBO_SHADER, CB_SETITEMDATA, static_cast<WPARAM>(index), data);
        return index;
    }
}

PageGraphics::PageGraphics() : SetupPage(IDD_PAGE_GRAPHICS)
{
    s_graphics = GraphicsChecks();
}

void PageGraphics::setLabels()
{
    graphicsDataExchange(m_hwnd, false);
}

BOOL PageGraphics::onInitDialog()
{
    namespace HW = HardwareInfo;
    const HWND d = m_hwnd;
    graphicsDataExchange(d, false);   // CDialog::OnInitDialog -> UpdateData(FALSE)
    setLabels();

    const int width = Options::getScreenWidth();
    const int height = Options::getScreenHeight();
    const int refresh = Options::getFullscreenRefreshRate();
    int selection = 0;
    for (int i = 0; i < HW::getNumberOfDisplayModes(); ++i)
    {
        const int w = HW::getDisplayModeWidth(i);
        const int h = HW::getDisplayModeHeight(i);
        const int r = HW::getDisplayModeRefreshRate(i);
        wchar_t text[248];
        swprintf_s(text, L"%i x %i @ %i Hz", w, h, r);
        addString(d, IDC_COMBO_RESOLUTION, text);
        if (width == w && height == h && refresh == r)
            selection = i;
    }
    if (selection < HW::getNumberOfDisplayModes())
        setCurSel(d, IDC_COMBO_RESOLUTION, selection);

    int shaderSelection = 0;
    if (HW::getPixelShaderMajorVersion() < 1 || HW::getPhysicalMemorySize() < 0x105)
    {
        Options::setMaxShaderVersion(0, 0);
        enable(d, IDC_COMBO_SHADER, false);
    }
    else
    {
        addShaderItem(d, 1093, -1);
        const int psMajor = HW::getPixelShaderMajorVersion();
        const int psMinor = HW::getPixelShaderMinorVersion();
        const int major = Options::getMaxShaderMajorVersion();
        const int minor = Options::getMaxShaderMinorVersion();
        if (psMajor >= 2)
        {
            addShaderItem(d, 1095, 0x14);
            addShaderItem(d, 1097, 0xe);
            addShaderItem(d, 1099, 0xb);
            if (major == 0)
                shaderSelection = 4;
            else if (major == 1)
                shaderSelection = (minor != 4) + 2;
            else if (major == 2)
                shaderSelection = 1;
        }
        else if (psMinor == 4)
        {
            addShaderItem(d, 1097, 0xe);
            addShaderItem(d, 1099, 0xb);
            if (major == 0)
                shaderSelection = 3;
            else if (major == 1)
                shaderSelection = (minor != 4) + 1;
        }
        else
        {
            addShaderItem(d, 1099, 0xb);
            if (major == 0)
                shaderSelection = 2;
            else if (major == 1)
                shaderSelection = 1;
        }
    }
    addShaderItem(d, 1101, 0);
    setCurSel(d, IDC_COMBO_SHADER, shaderSelection);

    s_graphics.hardwareCursor = HW::supportsHardwareMouseCursor() ? Options::getDisableHardwareMouseCursor() : 1;
    enable(d, IDC_CHECK_DISABLE_HW_CURSOR, HW::supportsHardwareMouseCursor());
    s_graphics.bump = Options::getDisableBumpMapping();
    s_graphics.windowed = Options::getWindowed();
    s_graphics.borderless = Options::getBorderlessWindow();
    s_graphics.lowTextures = Options::getLowDetailTextures();
    s_graphics.lowNormalMaps = Options::getLowDetailNormalMaps();
    s_graphics.multiPass = Options::getDisableMultiPass();
    s_graphics.tearing = Options::getAllowTearing();
    s_graphics.fastCursor = Options::getDisableFastMouseCursor();
    s_graphics.safeRenderer = Options::getUseSafeRenderer();
#ifdef SWG_SETUP_VULKAN_CHOICE
    {
        // x64 only: the renderer choice in the free column right of the check boxes.  Vulkan is offered only when the loader and a device the renderer
        // accepts exist (RendererChoice, no window); otherwise its radio button is greyed out and the label says why.  A "vulkan" read from options.cfg on a
        // machine where it is not usable is dropped (Direct3D 9 is what the client would fall back to anyway).  dropped, not chosen -- the
        // untouched default (Vulkan, key absent) must not turn into a written renderer=d3d9 just because the page was shown (Options::dropUnavailableVulkan).
        const RendererChoice::Probe &vulkan = RendererChoice::get();
        if (!vulkan.usable)
            Options::dropUnavailableVulkan();
        createChild(d, IDC_LABEL_RENDERER, L"STATIC", L"Renderer", SS_LEFT, 128, 42, 78, 8);
        createChild(d, IDC_RADIO_RENDERER_D3D9, L"BUTTON", L"Direct3D 9", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 128, 54, 78, 10);
        createChild(d, IDC_RADIO_RENDERER_VULKAN, L"BUTTON", L"Vulkan (DXVK)", BS_AUTORADIOBUTTON, 128, 66, 78, 10);
        createChild(d, IDC_STATIC_RENDERER_NOTE, L"STATIC", L"", SS_LEFT, 128, 80, 78, 60);
        setCheck(d, Options::getUseVulkan() ? IDC_RADIO_RENDERER_VULKAN : IDC_RADIO_RENDERER_D3D9, true);
        enable(d, IDC_RADIO_RENDERER_VULKAN, vulkan.usable);
        SetDlgItemTextW(d, IDC_STATIC_RENDERER_NOTE,
                        vulkan.usable ? L"Vulkan: the Direct3D 9 renderer on DXVK." : vulkan.reason.c_str());
    }
#endif
    if (HW::getPhysicalMemorySize() < 0x104)
    {
        Options::setDisableBumpMapping(true);
        s_graphics.bump = 1;
        enable(d, IDC_CHECK_DISABLE_BUMP, false);
        Options::setLowDetailTextures(true);
        Options::setLowDetailNormalMaps(true);
    }
    else if (HW::getPhysicalMemorySize() < 400)
    {
        Options::setDisableBumpMapping(true);
        s_graphics.bump = 1;
        Options::setLowDetailTextures(true);
        Options::setLowDetailNormalMaps(true);
    }
    // (no UpdateData(FALSE) here: the check boxes show the values after the following OnSetActive)
    return TRUE;
}

void PageGraphics::onSetActive()
{
    graphicsDataExchange(m_hwnd, false);   // CPropertyPage::OnSetActive (UpdateData(FALSE) after the first activation)
    setLabels();
}

void PageGraphics::onKillActive()
{
    apply();
    graphicsDataExchange(m_hwnd, true);    // CPropertyPage::OnKillActive -> UpdateData(TRUE)
}

void PageGraphics::apply()
{
    namespace HW = HardwareInfo;
    const HWND d = m_hwnd;
    graphicsDataExchange(d, true);
    const int mode = getCurSel(d, IDC_COMBO_RESOLUTION);
    if (mode != -1)
    {
        Options::setScreenWidth(HW::getDisplayModeWidth(mode));
        Options::setScreenHeight(HW::getDisplayModeHeight(mode));
        Options::setFullscreenRefreshRate(HW::getDisplayModeRefreshRate(mode));
    }
    const int shader = static_cast<int>(send(d, IDC_COMBO_SHADER, CB_GETITEMDATA, static_cast<WPARAM>(getCurSel(d, IDC_COMBO_SHADER))));
    if (shader == 0xb)
        Options::setMaxShaderVersion(1, 1);
    else if (shader == 0xe)
        Options::setMaxShaderVersion(1, 4);
    else if (shader == 0x14)
        Options::setMaxShaderVersion(2, 0);
    else if (shader == -1)
        Options::setMaxShaderVersion(-1, -1);
    else
        Options::setMaxShaderVersion(0, 0);
    Options::setWindowed(s_graphics.windowed == 1);
    Options::setBorderlessWindow(s_graphics.borderless == 1);
    Options::setDisableBumpMapping(s_graphics.bump == 1);
    Options::setDisableHardwareMouseCursor(s_graphics.hardwareCursor == 1);
    Options::setLowDetailTextures(s_graphics.lowTextures == 1);
    Options::setLowDetailNormalMaps(s_graphics.lowNormalMaps == 1);
    Options::setDisableMultiPass(s_graphics.multiPass == 1);
    Options::setAllowTearing(s_graphics.tearing == 1);
    Options::setDisableFastMouseCursor(s_graphics.fastCursor == 1);
    Options::setUseSafeRenderer(s_graphics.safeRenderer == 1);
#ifdef SWG_SETUP_VULKAN_CHOICE
    if (GetDlgItem(d, IDC_RADIO_RENDERER_VULKAN))
        Options::setUseVulkan(getCheck(d, IDC_RADIO_RENDERER_VULKAN) && IsWindowEnabled(GetDlgItem(d, IDC_RADIO_RENDERER_VULKAN)));
#endif
}

bool PageGraphics::onCommand(WORD id, WORD code, HWND control)
{
    switch (id)
    {
    case IDC_COMBO_RESOLUTION:
    case IDC_COMBO_SHADER:
        if (code == CBN_SELCHANGE)
        {
            apply();
            return true;
        }
        break;
    case IDC_CHECK_WINDOWED:
    case IDC_CHECK_BORDERLESS:
    case IDC_CHECK_DISABLE_BUMP:
    case IDC_CHECK_DISABLE_HW_CURSOR:
    case IDC_CHECK_LOW_DETAIL_TEXTURES:
    case IDC_CHECK_LOW_DETAIL_NORMAL_MAPS:
    case IDC_CHECK_DISABLE_MULTIPASS:
    case IDC_CHECK_ALLOW_TEARING:
    case IDC_CHECK_DISABLE_FAST_CURSOR:
    case IDC_CHECK_SAFE_RENDERER:
#ifdef SWG_SETUP_VULKAN_CHOICE
    case IDC_RADIO_RENDERER_D3D9:
    case IDC_RADIO_RENDERER_VULKAN:
#endif
        if (code == BN_CLICKED)
        {
            apply();
            return true;
        }
        break;
    default:
        break;
    }
    return SetupPage::onCommand(id, code, control);
}

#ifdef SWG_SETUP_VULKAN_CHOICE
// =======================================================================================================================================
// PageVisualQuality (no original counterpart)

namespace
{
    struct VisualControl
    {
        VisualQuality::Key key;
        int control;   // a list, or the check box of a boolean key
        int label;     // the list's label (0: the check box has its own text)
    };

    const VisualControl s_visualControls[] = {
        { VisualQuality::K_uiScale, IDC_COMBO_VQ_UI_SCALE, IDC_LABEL_VQ_UI_SCALE },
        { VisualQuality::K_anisotropicFiltering, IDC_COMBO_VQ_ANISOTROPIC, IDC_LABEL_VQ_ANISOTROPIC },
        { VisualQuality::K_renderScale, IDC_COMBO_VQ_RENDER_SCALE, IDC_LABEL_VQ_RENDER_SCALE },
        { VisualQuality::K_renderScaleFilter, IDC_COMBO_VQ_SCALE_FILTER, IDC_LABEL_VQ_SCALE_FILTER },
        { VisualQuality::K_msaa, IDC_COMBO_VQ_MSAA, IDC_LABEL_VQ_MSAA },
        { VisualQuality::K_smaa, IDC_CHECK_VQ_SMAA, 0 },
        { VisualQuality::K_shadowSoftness, IDC_COMBO_VQ_SHADOWS, IDC_LABEL_VQ_SHADOWS },
        { VisualQuality::K_hdr, IDC_CHECK_VQ_HDR, 0 },
        { VisualQuality::K_hdrHighlights, IDC_CHECK_VQ_HDR_HIGHLIGHTS, 0 },
        { VisualQuality::K_hdrPaperWhite, IDC_COMBO_VQ_PAPER_WHITE, IDC_LABEL_VQ_PAPER_WHITE },
        { VisualQuality::K_hdrPeak, IDC_COMBO_VQ_PEAK, IDC_LABEL_VQ_PEAK },
    };

    // the renderer the client will start with: the Graphics page's choice (Options), and only where Vulkan (DXVK) can run (a "vulkan" on a machine without it means
    // the Direct3D 9 fallback; the Graphics page drops it when it is shown).  Only the HDR keys depend on it (uiScale works on either renderer); "usable" says whether DXVK is there at all
    struct VisualQualityState
    {
        bool dxvk;          // DXVK chosen and usable
        bool dxvkUsable;    // DXVK can run on this machine
        bool improvementsOn;   // options.cfg does not say [ClientImprovements] enabled=0
    };

    VisualQualityState visualQualityState()
    {
        VisualQualityState st;
        st.dxvkUsable = RendererChoice::get().usable;
        st.dxvk = Options::getUseVulkan() && st.dxvkUsable;
        st.improvementsOn = Options::getImprovementsEnabled();
        return st;
    }
}

PageVisualQuality::PageVisualQuality() : SetupPage(IDD_PAGE_VISUAL_QUALITY)
{
}

BOOL PageVisualQuality::onInitDialog()
{
    SetDlgItemTextW(m_hwnd, IDC_STATIC_VQ_INTRO, VisualQuality::introText());
    fill();
    update();
    return TRUE;
}

void PageVisualQuality::onSetActive()
{
    update();   // the renderer may have changed on the Graphics page
}

void PageVisualQuality::onKillActive()
{
    apply();
}

void PageVisualQuality::fill()
{
    const HWND d = m_hwnd;
    const VisualQuality::Settings &s = Options::getVisualQuality();
    for (const VisualControl &c : s_visualControls)
    {
        if (VisualQuality::isBoolean(c.key))
        {
            setCheck(d, c.control, s[c.key] != 0);
            continue;
        }
        send(d, c.control, CB_RESETCONTENT);
        const int current = VisualQuality::normalize(c.key, s[c.key]);
        int selection = 0;
        for (const VisualQuality::Choice &choice : VisualQuality::choices(c.key, current))
        {
            const int index = addString(d, c.control, choice.label.c_str());
            send(d, c.control, CB_SETITEMDATA, static_cast<WPARAM>(index), static_cast<LPARAM>(choice.value));
            if (choice.value == current)
                selection = index;
        }
        setCurSel(d, c.control, selection);
    }
}

void PageVisualQuality::apply()
{
    const HWND d = m_hwnd;
    VisualQuality::Settings s = Options::getVisualQuality();
    for (const VisualControl &c : s_visualControls)
    {
        if (VisualQuality::isBoolean(c.key))
        {
            s[c.key] = getCheck(d, c.control) ? 1 : 0;
            continue;
        }
        const int index = getCurSel(d, c.control);
        if (index != CB_ERR)
            s[c.key] = static_cast<int>(send(d, c.control, CB_GETITEMDATA, static_cast<WPARAM>(index)));
    }
    Options::setVisualQuality(s);   // normalised by Options: nothing outside the plugin's ranges is stored
}

void PageVisualQuality::update()
{
    const HWND d = m_hwnd;
    const VisualQualityState st = visualQualityState();
    SetDlgItemTextW(d, IDC_STATIC_VQ_RENDERER, VisualQuality::rendererText(st.dxvk, st.dxvkUsable, st.improvementsOn).c_str());
    const VisualQuality::Settings &s = Options::getVisualQuality();
    for (const VisualControl &c : s_visualControls)
    {
        const bool usable = VisualQuality::enabled(c.key, s, st.dxvk, st.improvementsOn);
        enable(d, c.control, usable);
        if (c.label)
            enable(d, c.label, usable);
    }
}

bool PageVisualQuality::onCommand(WORD id, WORD code, HWND control)
{
    for (const VisualControl &c : s_visualControls)
    {
        if (c.control != id)
            continue;
        const bool boolean = VisualQuality::isBoolean(c.key);
        if ((boolean && code == BN_CLICKED) || (!boolean && code == CBN_SELCHANGE))
        {
            apply();
            update();
            return true;
        }
        break;
    }
    return SetupPage::onCommand(id, code, control);
}
#endif

// =======================================================================================================================================
// PageSound

namespace
{
    int s_disableAudio = 0;   // +0x130
    std::wstring s_milesVersion;   // +0x134

    void soundDataExchange(HWND d, bool save, bool labels)
    {
        ddxCheck(d, save, IDC_CHECK_DISABLE_AUDIO, s_disableAudio);
        if (!save)
        {
            SetDlgItemTextW(d, IDC_STATIC_MILES_VERSION, s_milesVersion.c_str());
            if (labels)
            {
                SetDlgItemTextW(d, IDC_CHECK_DISABLE_AUDIO, load(33).c_str());
                SetDlgItemTextW(d, IDC_LABEL_MILES_VERSION, load(34).c_str());
                SetDlgItemTextW(d, IDC_LABEL_SPEAKERS, load(35).c_str());
            }
        }
    }
}

PageSound::PageSound() : SetupPage(IDD_PAGE_SOUND)
{
    s_disableAudio = 0;
    s_milesVersion.clear();
}

void PageSound::setLabels()
{
    soundDataExchange(m_hwnd, false, true);
}

BOOL PageSound::onInitDialog()
{
    namespace HW = HardwareInfo;
    const HWND d = m_hwnd;
    soundDataExchange(d, false, false);   // CDialog::OnInitDialog -> UpdateData(FALSE)
    const int providers = HW::getNumberOfSoundProviders();
    s_disableAudio = providers < 1 ? 1 : Options::getDisableMiles();
    enable(d, IDC_CHECK_DISABLE_AUDIO, providers > 0);
    enable(d, IDC_COMBO_SOUND_PROVIDER, providers > 0);
    s_milesVersion = HW::getMilesVersionString();
    if (providers == 0)
    {
        addString(d, IDC_COMBO_SOUND_PROVIDER, load(92).c_str());
        setCurSel(d, IDC_COMBO_SOUND_PROVIDER, 0);
    }
    else
    {
        for (int i = 0; i < HW::getNumberOfSoundProviders(); ++i)
            addString(d, IDC_COMBO_SOUND_PROVIDER, HW::getSoundProvider(i));
        int windowsConfiguration = 0;
        for (; windowsConfiguration < HW::getNumberOfSoundProviders(); ++windowsConfiguration)
            if (_wcsicmp(L"Windows Speaker Configuration", HW::getSoundProvider(windowsConfiguration)) == 0)
                break;
        int selection = HW::getNumberOfSoundProviders();
        const wchar_t *const current = Options::getSoundProvider();
        if (current && *current)
        {
            for (selection = 0; selection < HW::getNumberOfSoundProviders(); ++selection)
                if (_wcsicmp(Options::getSoundProvider(), HW::getSoundProvider(selection)) == 0)
                    break;
        }
        if (selection == HW::getNumberOfSoundProviders())
            selection = windowsConfiguration;
        setCurSel(d, IDC_COMBO_SOUND_PROVIDER, selection);
    }
    soundDataExchange(d, false, false);
    setLabels();
    return TRUE;
}

void PageSound::onSetActive()
{
    soundDataExchange(m_hwnd, false, false);
    setLabels();
}

void PageSound::apply()
{
    soundDataExchange(m_hwnd, true, false);
    Options::setDisableMiles(s_disableAudio == 1);
    Options::setSoundProvider(HardwareInfo::getSoundProvider(getCurSel(m_hwnd, IDC_COMBO_SOUND_PROVIDER)));
}

bool PageSound::onCommand(WORD id, WORD code, HWND control)
{
    if ((id == IDC_CHECK_DISABLE_AUDIO && code == BN_CLICKED) || (id == IDC_COMBO_SOUND_PROVIDER && code == CBN_SELCHANGE))
    {
        apply();
        return true;
    }
    return SetupPage::onCommand(id, code, control);
}

// =======================================================================================================================================
// PageGame

namespace
{
    int s_disableLod = 0;   // +0x1D8
    int s_skipIntro = 0;    // +0x1DC

    void gameDataExchange(HWND d, bool save, bool labels)
    {
        ddxCheck(d, save, IDC_CHECK_DISABLE_LOD, s_disableLod);
        ddxCheck(d, save, IDC_CHECK_SKIP_INTRO, s_skipIntro);
        if (!save && labels)
        {
            SetDlgItemTextW(d, IDC_CHECK_SKIP_INTRO, load(37).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_LOD, load(38).c_str());
            SetDlgItemTextW(d, IDC_LABEL_LANGUAGE, load(1064).c_str());
            SetDlgItemTextW(d, IDC_CHECK_ENABLE_JOYSTICK, load(1105).c_str());
            SetDlgItemTextW(d, IDC_LABEL_JOYSTICK, load(1107).c_str());
            SetDlgItemTextW(d, IDC_CHECK_FORCE_FEEDBACK, load(1108).c_str());
        }
    }
}

PageGame::PageGame() : SetupPage(IDD_PAGE_GAME), m_languageChanged(false)
{
    s_disableLod = 0;
    s_skipIntro = 0;
}

void PageGame::setLabels()
{
    gameDataExchange(m_hwnd, false, true);
}

BOOL PageGame::onInitDialog()
{
    namespace HW = HardwareInfo;
    const HWND d = m_hwnd;
    gameDataExchange(d, false, false);   // CDialog::OnInitDialog -> UpdateData(FALSE)
    s_disableLod = Options::getDisableLodManager();
    s_skipIntro = Options::getSkipIntro();
    const int joysticks = HW::getNumberOfJoysticks();
    bool forceFeedback = false;
    if (joysticks == 0)
    {
        enable(d, IDC_CHECK_ENABLE_JOYSTICK, false);
        enable(d, IDC_COMBO_JOYSTICK, false);
    }
    else
    {
        for (int i = 0; i < joysticks; ++i)
            addString(d, IDC_COMBO_JOYSTICK, HW::getJoystickName(i));
        setCheck(d, IDC_CHECK_ENABLE_JOYSTICK, Options::getUseJoysticks());
        setCurSel(d, IDC_COMBO_JOYSTICK, Options::getUseJoystick());
        if (HW::joystickSupportsForceFeedback(Options::getUseJoystick()))
        {
            setCheck(d, IDC_CHECK_FORCE_FEEDBACK, Options::getEnableForceFeedback());
            forceFeedback = true;
        }
    }
    if (!forceFeedback)
    {
        enable(d, IDC_CHECK_FORCE_FEEDBACK, false);
        setCheck(d, IDC_CHECK_FORCE_FEEDBACK, false);
    }
    addString(d, IDC_COMBO_LANGUAGE, L"English");
    addString(d, IDC_COMBO_LANGUAGE, L"Japanese");
    if (std::wcsncmp(Options::getDefaultLocale(), L"ja", 2) == 0)
    {
        setCurSel(d, IDC_COMBO_LANGUAGE, 1);
        m_defaultLocale = L"ja";
        m_fontLocale = L"j5";
    }
    else
    {
        m_defaultLocale = L"en";
        m_fontLocale = L"en";
        setCurSel(d, IDC_COMBO_LANGUAGE, 0);
    }
    gameDataExchange(d, false, false);
    setLabels();
    return TRUE;
}

void PageGame::onSetActive()
{
    gameDataExchange(m_hwnd, false, false);
    setLabels();
}

void PageGame::apply()
{
    const HWND d = m_hwnd;
    gameDataExchange(d, true, false);
    Options::setDisableLodManager(s_disableLod == 1);
    Options::setSkipIntro(s_skipIntro == 1);
    Options::setUseJoysticks(getCheck(d, IDC_CHECK_ENABLE_JOYSTICK));
    Options::setEnableForceFeedback(getCheck(d, IDC_CHECK_FORCE_FEEDBACK));
    Options::setUseJoystick(getCurSel(d, IDC_COMBO_JOYSTICK));
    if (m_languageChanged)
    {
        Options::setDefaultLocale(m_defaultLocale);
        Options::setFontLocale(m_fontLocale);
    }
}

void PageGame::onJoystickChanged()
{
    const HWND d = m_hwnd;
    if (HardwareInfo::joystickSupportsForceFeedback(getCurSel(d, IDC_COMBO_JOYSTICK)))
    {
        if (!IsWindowEnabled(GetDlgItem(d, IDC_CHECK_FORCE_FEEDBACK)))
        {
            enable(d, IDC_CHECK_FORCE_FEEDBACK, true);
            setCheck(d, IDC_CHECK_FORCE_FEEDBACK, true);
        }
    }
    else
    {
        enable(d, IDC_CHECK_FORCE_FEEDBACK, false);
        setCheck(d, IDC_CHECK_FORCE_FEEDBACK, false);
    }
    apply();
}

void PageGame::onEnableJoystick()
{
    const HWND d = m_hwnd;
    if (HardwareInfo::getNumberOfJoysticks() == 0)
        enable(d, IDC_COMBO_JOYSTICK, false);
    else
    {
        const bool checked = getCheck(d, IDC_CHECK_ENABLE_JOYSTICK);
        enable(d, IDC_COMBO_JOYSTICK, checked);
        if (checked)
        {
            onJoystickChanged();
            apply();
            return;
        }
    }
    enable(d, IDC_CHECK_FORCE_FEEDBACK, false);
    setCheck(d, IDC_CHECK_FORCE_FEEDBACK, false);
    apply();
}

void PageGame::onLanguageChanged()
{
    m_languageChanged = true;
    if (getCurSel(m_hwnd, IDC_COMBO_LANGUAGE) == 1)
    {
        m_defaultLocale = L"ja";
        m_fontLocale = L"j5";
    }
    else
    {
        m_defaultLocale = L"en";
        m_fontLocale = L"en";
    }
    apply();
}

bool PageGame::onCommand(WORD id, WORD code, HWND control)
{
    if ((id == IDC_CHECK_SKIP_INTRO || id == IDC_CHECK_DISABLE_LOD || id == IDC_CHECK_FORCE_FEEDBACK) && code == BN_CLICKED)
    {
        apply();
        return true;
    }
    if (id == IDC_CHECK_ENABLE_JOYSTICK && code == BN_CLICKED)
    {
        onEnableJoystick();
        return true;
    }
    if (id == IDC_COMBO_JOYSTICK && code == CBN_SELCHANGE)
    {
        onJoystickChanged();
        return true;
    }
    if (id == IDC_COMBO_LANGUAGE && code == CBN_SELCHANGE)
    {
        onLanguageChanged();
        return true;
    }
    return SetupPage::onCommand(id, code, control);
}

// =======================================================================================================================================
// PageAdvanced

namespace
{
    struct AdvancedChecks
    {
        int preload = 0;        // +0x88 IDC_CHECK_DISABLE_PRELOAD
        int characters = 0;     // +0x8C IDC_CHECK_LOW_DETAIL_CHARACTERS
        int meshes = 0;         // +0x90 IDC_CHECK_LOW_DETAIL_MESHES
        int textureBaking = 0;  // +0x98
        int fileCaching = 0;    // +0x9C
        int asyncLoader = 0;    // +0xA0
    };
    AdvancedChecks s_advanced;
    std::wstring s_gameMemory;  // +0x94

    void advancedDataExchange(HWND d, bool save)
    {
        ddxCheck(d, save, IDC_CHECK_DISABLE_PRELOAD, s_advanced.preload);
        ddxCheck(d, save, IDC_CHECK_LOW_DETAIL_CHARACTERS, s_advanced.characters);
        ddxCheck(d, save, IDC_CHECK_LOW_DETAIL_MESHES, s_advanced.meshes);
        ddxCheck(d, save, IDC_CHECK_DISABLE_TEXTURE_BAKING, s_advanced.textureBaking);
        ddxCheck(d, save, IDC_CHECK_DISABLE_FILE_CACHING, s_advanced.fileCaching);
        ddxCheck(d, save, IDC_CHECK_DISABLE_ASYNC_LOADER, s_advanced.asyncLoader);
        if (!save)
        {
            SetDlgItemTextW(d, IDC_STATIC_GAME_MEMORY, s_gameMemory.c_str());
            SetDlgItemTextW(d, IDC_LABEL_DEBUG_ONLY, load(39).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_PRELOAD, load(40).c_str());
            SetDlgItemTextW(d, IDC_CHECK_LOW_DETAIL_CHARACTERS, load(41).c_str());
            SetDlgItemTextW(d, IDC_CHECK_LOW_DETAIL_MESHES, load(42).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_TEXTURE_BAKING, load(43).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_FILE_CACHING, load(44).c_str());
            SetDlgItemTextW(d, IDC_CHECK_DISABLE_ASYNC_LOADER, load(45).c_str());
            SetDlgItemTextW(d, IDC_LABEL_GAME_MEMORY, load(46).c_str());
            SetDlgItemTextW(d, IDC_LABEL_GAME_MEMORY_HINT, load(47).c_str());
        }
    }
}

PageAdvanced::PageAdvanced() : SetupPage(IDD_PAGE_ADVANCED)
{
    s_advanced = AdvancedChecks();
    s_gameMemory.clear();
}

BOOL PageAdvanced::onInitDialog()
{
    advancedDataExchange(m_hwnd, false);   // CDialog::OnInitDialog -> UpdateData(FALSE)
    update();
    return TRUE;
}

void PageAdvanced::onSetActive()
{
    advancedDataExchange(m_hwnd, false);
    update();
}

void PageAdvanced::update()
{
    s_advanced.preload = Options::getDisableWorldPreloading();
    s_advanced.characters = Options::getLowDetailCharacters();
    s_advanced.meshes = Options::getLowDetailMeshes();
    s_advanced.textureBaking = Options::getDisableTextureBaking();
    s_advanced.fileCaching = Options::getDisableFileCaching();
    s_advanced.asyncLoader = Options::getDisableAsynchronousLoader();
    s_gameMemory = format(L"%I64d MB", Options::getGameMemorySizeMb());
    if (HardwareInfo::getPhysicalMemorySize() < 0x104)
    {
        Options::setLowDetailMeshes(true);
        s_advanced.meshes = 1;
        enable(m_hwnd, IDC_CHECK_LOW_DETAIL_MESHES, false);
    }
    else if (HardwareInfo::getPhysicalMemorySize() < 400)
    {
        Options::setLowDetailMeshes(true);
        s_advanced.meshes = 1;
    }
    advancedDataExchange(m_hwnd, false);
}

void PageAdvanced::apply()
{
    advancedDataExchange(m_hwnd, true);
    Options::setDisableWorldPreloading(s_advanced.preload == 1);
    Options::setLowDetailCharacters(s_advanced.characters == 1);
    Options::setLowDetailMeshes(s_advanced.meshes == 1);
    Options::setDisableTextureBaking(s_advanced.textureBaking == 1);
    Options::setDisableFileCaching(s_advanced.fileCaching == 1);
    Options::setDisableAsynchronousLoader(s_advanced.asyncLoader == 1);
}

bool PageAdvanced::onCommand(WORD id, WORD code, HWND control)
{
    // the message map also lists control 1013, which no template contains
    if (code == BN_CLICKED &&
        (id == 1013 || id == IDC_CHECK_DISABLE_PRELOAD || id == IDC_CHECK_LOW_DETAIL_CHARACTERS || id == IDC_CHECK_LOW_DETAIL_MESHES ||
         id == IDC_CHECK_DISABLE_TEXTURE_BAKING || id == IDC_CHECK_DISABLE_FILE_CACHING || id == IDC_CHECK_DISABLE_ASYNC_LOADER))
    {
        apply();
        return true;
    }
    return SetupPage::onCommand(id, code, control);
}

// =======================================================================================================================================
// PageDebug

PageDebug::PageDebug() : SetupPage(IDD_PAGE_DEBUG)
{
}

BOOL PageDebug::onInitDialog()
{
    setLabels();
    return TRUE;
}

void PageDebug::onSetActive()
{
    setLabels();
}

// DoDataExchange: labels and the four values
void PageDebug::setLabels()
{
    setText(IDC_LABEL_CRASH_LOGS, load(48));
    setText(IDC_LABEL_STATION_ID, load(49));
    setText(IDC_LABEL_HARDWARE_INFO, load(50));
    setText(IDC_LABEL_CONTACT, load(51));
    setText(IDC_BUTTON_CONFIGURE, load(70));
    updateValues();
}

void PageDebug::updateValues()
{
    setText(IDC_STATIC_CRASH_LOGS, load(ClientRegistry::getSendCrashLogs() ? 77 : 76));
    setText(IDC_STATIC_CONTACT, load(Options::getAllowCustomerContact() ? 78 : 79));
    setText(IDC_STATIC_HARDWARE_INFO, load(ClientRegistry::getSendHardwareInformation() ? 78 : 79));
    setText(IDC_STATIC_STATION_ID, load(Options::getIncludeStationId() ? 78 : 79));
}

bool PageDebug::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_CONFIGURE && code == BN_CLICKED)
    {
        runCrashLogWizard();
        updateValues();
        return true;
    }
    return SetupPage::onCommand(id, code, control);
}
