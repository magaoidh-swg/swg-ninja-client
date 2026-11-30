// SwgCuiNetStatus.cpp -- see SwgCuiNetStatus.h.
#include "SwgCuiNetStatus.h"

#include "Clock.h"
#include "CombatHudNetStats.h"
#include "CuiLoginManager.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"

#include <cstdio>

const char *const SwgCuiNetStatus::MediatorName = "WS_NetStatus";
const char *const SwgCuiNetStatus::PagePath = "/pda.netStatus";

namespace
{
    UIString formatted(const char *format, int value)
    {
        char buffer[256];                                                       // 0x100 bytes (a shared static buffer in the original)
        _snprintf(buffer, sizeof(buffer), format, value);
        buffer[sizeof(buffer) - 1] = 0;
        return UIUnicode::narrowToWide(buffer);
    }

    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

SwgCuiNetStatus::SwgCuiNetStatus(UIPage &page)
: CuiMediator("SwgCuiNetStatus", page),
  m_textPing(nullptr),
  m_textPacketLoss(nullptr),
  m_textBandwidth(nullptr),
  m_textFps(nullptr),
  m_lastPing(-1),
  m_lastPacketLoss(-1),
  m_lastFps(-1),
  m_timer(0.0f),
  m_first(true),
  m_lastRecvBytes(0),
  m_lastSendBytes(0)
{
    getCodeDataObject(TUIText, m_textPing, "textPing", false);                  // type 0x23
    getCodeDataObject(TUIText, m_textPacketLoss, "textPacketLoss", false);
    getCodeDataObject(TUIText, m_textBandwidth, "textBandwidth", false);
    getCodeDataObject(TUIText, m_textFps, "textFps", false);                    // the inline Fatal
    if (m_textPing)
        m_textPing->SetPreLocalized(true);
    if (m_textPacketLoss)
        m_textPacketLoss->SetPreLocalized(true);
    if (m_textBandwidth)
        m_textBandwidth->SetPreLocalized(true);
    if (m_textFps)
        m_textFps->SetPreLocalized(true);
    setStickyVisible(true);
    if (!hasState(MS_closeable))
        setState(MS_closeable);                                                 // states |= 4
    if (!hasState(MS_closeDeactivates))
        setState(MS_closeDeactivates);                                          // states |= 0x4000
}

SwgCuiNetStatus::~SwgCuiNetStatus()
{
}

void SwgCuiNetStatus::performActivate()
{
    setIsUpdating(true);
    m_first = true;                                                             // +0xa4 = 1
    // the texts at +0x84 / +0x88 / +0x8c are cleared (the fps text +0x90 is left as it is). The original calls them unchecked;
    // the null checks only matter for a page without these optional CodeData entries.
    if (m_textPing)
        clearText(*m_textPing);
    if (m_textPacketLoss)
        clearText(*m_textPacketLoss);
    if (m_textBandwidth)
        clearText(*m_textBandwidth);
}

void SwgCuiNetStatus::performDeactivate()
{
    setIsUpdating(false);
}

void SwgCuiNetStatus::updateResolution()
{
    // the text only changes when one of the two sampled rates changes
    if (m_lastRecvBytes == CombatHud::NetStats::getRecvBytesPerSecond() && m_lastSendBytes == CombatHud::NetStats::getSendBytesPerSecond())
        return;
    m_lastRecvBytes = CombatHud::NetStats::getRecvBytesPerSecond();
    m_lastSendBytes = CombatHud::NetStats::getSendBytesPerSecond();
    // printf("%1.1f/%1.1f", received / 1024, sent / 1024): the products are floats (fild, fmul = 0.0009765625f) widened to double for printf
    const double received = static_cast<double>(static_cast<float>(m_lastRecvBytes) * 0.0009765625f);
    const double sent = static_cast<double>(static_cast<float>(m_lastSendBytes) * 0.0009765625f);
    char buffer[256];
    _snprintf(buffer, sizeof(buffer), "%1.1f/%1.1f", received, sent);
    buffer[sizeof(buffer) - 1] = 0;
    if (m_textBandwidth)
        m_textBandwidth->SetLocalText(UIUnicode::narrowToWide(buffer));
}

void SwgCuiNetStatus::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    m_timer = deltaTimeSecs + m_timer;
    updateResolution();
    if (!(m_timer >= 0.3f))                                                     // fcomp (0.3f)
        return;

    m_timer = 0.0f;
    const unsigned int clusterId = CuiLoginManager::getConnectedClusterId();
    if (clusterId == 0)
    {
        if (!m_first)
        {
            m_first = true;
            if (m_textPing)
                clearText(*m_textPing);
            if (m_textPacketLoss)
                clearText(*m_textPacketLoss);
        }
    }
    else
    {
        CuiLoginManager::ClusterInfo *const cluster = CuiLoginManager::findClusterInfo(clusterId);
        if (cluster)
        {
            const int ping = static_cast<int>(cluster->ping.getAverageMs());
            if (m_first || ping != m_lastPing)
            {
                if (m_textPing)
                    m_textPing->SetLocalText(formatted("%3d", ping));
                m_lastPing = ping;
            }
            const int loss = 100 - static_cast<int>(cluster->ping.getSuccessRatio() * 100.0f);     // * (100.0f), __ftol
            if (m_first || loss != m_lastPacketLoss)
            {
                if (m_textPacketLoss)
                    m_textPacketLoss->SetLocalText(formatted("%3d%%", loss));
                m_lastPacketLoss = loss;
            }
            m_first = false;
        }
    }

    // __ftol(Clock::invFrameTime() + 0.5): the frame rate, rounded
    const int fps = static_cast<int>(Clock::invFrameTime() + 0.5f);             // fld; fadd qword (0.5)
    if (fps != m_lastFps)
    {
        m_lastFps = fps;
        if (m_textFps)
            m_textFps->SetLocalText(formatted("%d", fps));
    }
}
