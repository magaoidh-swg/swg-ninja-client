// SwgCuiReticle.cpp -- see SwgCuiReticle.h.
#include "SwgCuiReticle.h"

#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cstdio>
#include <string>

namespace
{
    SwgCuiReticle::Services s_services;
    bool s_unimplementedLogged[3] = { false, false, false };

    void unimplementedOnce(int slot, const char *what)
    {
        if (!s_unimplementedLogged[slot])
        {
            s_unimplementedLogged[slot] = true;
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
        }
    }
}

SwgCuiReticle::Services &SwgCuiReticle::services() { return s_services; }

void SwgCuiReticle::resetServices()
{
    s_services = Services();
    for (bool &logged : s_unimplementedLogged)
        logged = false;
}

SwgCuiReticle::SwgCuiReticle(UIPage &page)
: CuiMediator("SwgCuiReticle", page),
  m_out(nullptr),
  m_in(nullptr),
  m_inSpanWidth(0),
  m_inSpanHeight(0),
  m_pageSpanWidth(0),
  m_pageSpanHeight(0),
  m_text(nullptr)
{
    getCodeDataObject(TUIPage, m_out, "out", false);
    getCodeDataObject(TUIPage, m_in, "in", false);
    getCodeDataObject(TUIText, m_text, "text", false);

    m_inSpanWidth = m_in->GetMaximumSize().x - m_in->GetMinimumSize().x;
    m_inSpanHeight = m_in->GetMaximumSize().y - m_in->GetMinimumSize().y;
    m_pageSpanWidth = page.GetMaximumSize().x - page.GetMinimumSize().x;
    m_pageSpanHeight = page.GetMaximumSize().y - page.GetMinimumSize().y;
}

SwgCuiReticle::~SwgCuiReticle()
{
    m_out = nullptr;
    m_in = nullptr;
    m_text = nullptr;
}

void SwgCuiReticle::performDeactivate()
{
    m_out->SetEnabled(false);
    m_in->SetEnabled(false);
}

float SwgCuiReticle::updateReticle(ObjectHandle player, ObjectHandle camera, ObjectHandle target)
{
    (void)player;

    bool shown = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (target)
    {
        bool contained = false;
        if (s_services.isTargetContained)
            contained = s_services.isTargetContained(target);
        else
            unimplementedOnce(0, "SwgCuiReticle::updateReticle: the target's container test is not bound; the target counts as not contained");

        if (!contained)
        {
            float world[3] = { 0.0f, 0.0f, 0.0f };
            if (s_services.getAimPoint)
                s_services.getAimPoint(target, world);
            else
                unimplementedOnce(1, "SwgCuiReticle::updateReticle: the target's aim point (joint spine3 / head or the appearance center) is not bound; the aim point is the origin");

            if (s_services.project)
                shown = s_services.project(camera, world, x, y, z);
            else
                unimplementedOnce(2, "SwgCuiReticle::updateReticle: the camera projection (Camera::projectInCameraSpace) is not bound; the reticle stays hidden");
        }
    }

    if (!shown)
    {
        if (isActive())
            deactivate();
        return 0.0f;                                                            // the constant
    }

    if (!isActive())
        activate(nullptr);
    getPage().SetSize(getPage().GetMaximumSize());

    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%d%%", 0);
    m_text->SetLocalText(UIUnicode::narrowToWide(buffer));

    // x and y are truncated; the page is centred on the point (the size halves round toward zero)
    const int px = static_cast<int>(x) - getPage().GetSize().x / 2;
    const int py = static_cast<int>(y) - getPage().GetSize().y / 2;
    getPage().SetLocation(UIPoint(px, py), false);
    return z;
}

void SwgCuiReticle::setRotation(float rotation)
{
    if (m_out->IsVisible())
        m_out->SetRotation(rotation);
    else
        m_in->SetRotation(rotation);
}
