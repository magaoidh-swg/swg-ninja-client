// CuiBackdrop.cpp -- see CuiBackdrop.h.
#include "CuiBackdrop.h"

#include "CuiDialogsHost.h"
#include "Fatal.h"
#include "UIClock.h"
#include "UILowerString.h"
#include "UIPage.h"

#include <cstdio>

namespace
{
    int s_lastFrame = 0;
}

CuiBackdrop *CuiBackdrop::ms_instance = nullptr;

CuiBackdrop::SceneRenderer::SceneRenderer()
: UIWidget(),
  UINotification(),
  m_owner(nullptr),
  m_scene(nullptr)
{
    UIClock::gUIClock().Listen(this);                               // on the clock's notification server (+0x1c)
}

CuiBackdrop::SceneRenderer::~SceneRenderer()
{
    UIClock::gUIClock().StopListening(this);
    setScene(nullptr, nullptr);
}

const char *CuiBackdrop::SceneRenderer::GetTypeName() const { return "CuiBackdropSceneRenderer"; }
UIBaseObject *CuiBackdrop::SceneRenderer::Clone() const { return new SceneRenderer; }
UIStyle *CuiBackdrop::SceneRenderer::GetStyle() const { return nullptr; }
void CuiBackdrop::SceneRenderer::Render(UICanvas &) const {}

void CuiBackdrop::SceneRenderer::setScene(CuiBackdropOwner *owner, CuiBackdropScene *scene)
{
    if (m_owner)
    {
        delete m_owner;
        m_owner = nullptr;
    }
    if (m_scene)
    {
        delete m_scene;
        m_scene = nullptr;
    }
    m_owner = owner;
    m_scene = scene;
}

void CuiBackdrop::SceneRenderer::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code)
{
    if (IsEnabled() && IsVisible() && m_scene)                      // attribute bits 4 and 1
    {
        const int frame = CuiDialogsHost::get().getFrameNumber();
        if (s_lastFrame != frame)
        {
            m_scene->begin();
            m_scene->alter(CuiDialogsHost::get().getFrameTime());   // Clock::frameTime
            m_scene->render();
            s_lastFrame = frame;
        }
    }
}

CuiBackdrop::CuiBackdrop(UIPage &page)
: CuiMediator("CuiBackdrop", page),
  m_renderer(nullptr),
  m_count(0),
  m_backdrops(nullptr)
{
    m_renderer = new SceneRenderer;
    page.AddChild(m_renderer);                                      // vtable +0x40
    m_renderer->SetSize(page.GetSize());                            // vtable +0x78 with CuiMediator page +0x34
    m_renderer->SetLocation(0, 0, false);
    m_renderer->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "1,1");
    ms_instance = this;
    if (getCodeData())
    {
        if (getCodeData()->GetPropertyInteger(UILowerString("BackdropCount"), m_count))
        {
            m_backdrops = new UIWidget *[static_cast<size_t>(m_count > 0 ? m_count : 1)];
            for (int i = 0; i < m_count; ++i)
            {
                m_backdrops[i] = nullptr;
                char name[64];
                std::snprintf(name, sizeof(name), "Backdrop%02d", i);
                UIBaseObject *const object = getCodeDataObject(getCodeData(), TUIWidget, name, false);
                if (!object || !object->IsA(TUIWidget))
                    Fatal("Unable to find CodeData object '%s' from '%s'", name, page.GetFullPath().c_str());
                else
                    m_backdrops[i] = static_cast<UIWidget *>(object);
            }
        }
    }
    page.SetBackgroundColor(UIColor::black);
}

CuiBackdrop::~CuiBackdrop()
{
    m_renderer = nullptr;
    if (ms_instance == this)
        ms_instance = nullptr;
    delete[] m_backdrops;
    m_backdrops = nullptr;
}

void CuiBackdrop::performActivate()
{
    m_renderer->SetEnabled(true);
    m_renderer->SetVisible(true);                                   // vtable +0xb4
}

void CuiBackdrop::performDeactivate()
{
    m_renderer->SetEnabled(false);
    m_renderer->SetVisible(false);
}

void CuiBackdrop::setScene(CuiBackdropOwner *owner, CuiBackdropScene *scene)
{
    if (m_renderer)
        m_renderer->setScene(owner, scene);
}

// the test `-1 < index || index < count` of the original is always true
void CuiBackdrop::select(int index)
{
    for (int i = 0; i < m_count; ++i)
        if (m_backdrops[i])
            m_backdrops[i]->SetVisible(i == index);
}

void CuiBackdrop::selectBackdrop(int index)
{
    if (ms_instance)
        ms_instance->select(index);
}

CuiBackdrop *CuiBackdrop::getInstance() { return ms_instance; }
