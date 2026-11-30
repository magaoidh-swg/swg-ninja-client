// CuiRenderCheck.cpp -- see CuiRenderCheck.h.  Test support of the client, not a reconstruction of a function of the original.
#include "CuiRenderCheck.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "Appearance.h"
#include "CrcStrings.h"
#include "CuiManager.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Log.h"
#include "Object.h"
#include "SkeletalAppearance2.h"
#include "Skeleton.h"
#include "Transform.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "clientGraphics/Graphics.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    std::string s_directory;
    bool s_directoryRead = false;

    // the avatar page shots
    int s_state = 0;
    bool s_done = false;
    float s_defaultYaw = 0.0f;
    ULONGLONG s_stateTick = 0;
    int s_stateFrames = 0;
    std::vector<UIWidget *> s_hiddenPages;
    UIWidget *s_hiddenViewer = nullptr;

    // the login shot
    int s_loginState = 0;
    bool s_loginDone = false;
    ULONGLONG s_loginTick = 0;
    int s_loginFrames = 0;

    bool s_savedDrawCursor = true;
    std::string s_pendingShot;                       // written by afterDraw of the frame that asked for it

    const float kQuarterTurn = 1.5707964f;
    const ULONGLONG kSettleMilliseconds = 2500;      // the viewer eases its camera distance after a yaw change (CuiWidget3dObjectListViewer::Notify, time based)

    void writeLine(const std::string &line)
    {
        const std::string path = s_directory + "\\w25_render.txt";
        if (FILE *const file = std::fopen(path.c_str(), "a"))
        {
            std::fprintf(file, "%s\n", line.c_str());
            std::fclose(file);
        }
    }

    std::string rectText(const UIRect &r)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "%ld,%ld,%ld,%ld", static_cast<long>(r.left), static_cast<long>(r.top), static_cast<long>(r.right), static_cast<long>(r.bottom));
        return text;
    }

    void enterState(int state)
    {
        s_state = state;
        s_stateTick = GetTickCount64();
        s_stateFrames = 0;
    }

    bool settled() { return s_stateFrames >= 3 && GetTickCount64() - s_stateTick >= kSettleMilliseconds; }

    void hideCursor()
    {
        UIManager &manager = UIManager::gUIManager();
        s_savedDrawCursor = manager.GetDrawCursor();
        manager.SetDrawCursor(false);
    }

    void restoreCursor() { UIManager::gUIManager().SetDrawCursor(s_savedDrawCursor); }

    // every visible widget child of the root page but the backdrop's /Back goes out for this frame
    void hideAllButBackdrop()
    {
        UIPage *const root = CuiManager::getRootPage();
        if (!root)
            return;
        const UIBaseObject::UIObjectList &children = root->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            if (!(*i)->IsA(TUIWidget))
                continue;
            UIWidget *const widget = static_cast<UIWidget *>(*i);
            if (!widget->IsVisible() || widget->GetName() == "Back")
                continue;
            widget->SetVisible(false);
            s_hiddenPages.push_back(widget);
        }
    }

    void showHidden()
    {
        for (size_t i = 0; i < s_hiddenPages.size(); ++i)
            s_hiddenPages[i]->SetVisible(true);
        s_hiddenPages.clear();
        if (s_hiddenViewer)
            s_hiddenViewer->SetVisible(true);
        s_hiddenViewer = nullptr;
    }

    // the joint "head" of the shown skeleton, in object space (the joint-to-root transform of the display LOD skeleton)
    bool headJoint(Object &object, float out[3])
    {
        Appearance *const appearance = object.getAppearance();
        SkeletalAppearance2 *const skeletal = appearance && appearance->asSkeletalAppearance2() ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
        Skeleton *const skeleton = skeletal ? skeletal->getDisplayLodSkeleton() : nullptr;
        if (!skeleton)
            return false;
        int index = -1;
        bool found = false;
        skeleton->findTransformIndex(TemporaryCrcString("head", true), &index, &found);
        if (!found || index < 0 || index >= skeleton->getTransformCount())
            return false;
        const Transform &t = skeleton->getJointToRootTransformArray()[index];
        out[0] = t.matrix[0][3];
        out[1] = t.matrix[1][3];
        out[2] = t.matrix[2][3];
        return true;
    }

    std::string commonFields(const char *name)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "shot=%s;screen=%d,%d;fill=%d", name, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(),
                      static_cast<int>(Graphics::getFillMode()));
        return text;
    }

    // the line of an avatar shot: where the head joint and a point 9 cm in front of it and 2 cm up (the face) project in the viewer, the pixels of 10 cm at the head, and
    // the cosine between the creature's forward axis (+z) and the direction from the head to the camera (> 0: the camera sees the face)
    void describeAvatarShot(const char *name, CuiWidget3dObjectListViewer &viewer)
    {
        std::string line = commonFields(name);
        char text[256];
        std::snprintf(text, sizeof(text), ";viewer=%s;yaw=%.4f", rectText(viewer.getRenderRect()).c_str(), static_cast<double>(viewer.getCameraYaw()));
        line += text;
        Object *const creature = viewer.getLastObject();
        float head[3] = { 0.0f, 0.0f, 0.0f };
        if (creature && viewer.getCamera() && headJoint(*creature, head))
        {
            const float face[3] = { head[0], head[1] + 0.02f, head[2] + 0.09f };   // the nose bridge of the human preview creature (between the eyes and the nose)
            const float above[3] = { head[0], head[1] + 0.10f, head[2] };
            UIPoint headPoint(0, 0), facePoint(0, 0), abovePoint(0, 0);
            const bool headIn = viewer.projectObjectPoint(creature, head, headPoint);
            const bool faceIn = viewer.projectObjectPoint(creature, face, facePoint);
            const bool aboveIn = viewer.projectObjectPoint(creature, above, abovePoint);
            const UIRect &render = viewer.getRenderRect();
            const Transform &o2w = creature->getTransform_o2w();
            const Transform &camera = viewer.getCamera()->getTransform_o2w();
            const double hx = o2w.matrix[0][0] * head[0] + o2w.matrix[0][1] * head[1] + o2w.matrix[0][2] * head[2] + o2w.matrix[0][3];
            const double hy = o2w.matrix[1][0] * head[0] + o2w.matrix[1][1] * head[1] + o2w.matrix[1][2] * head[2] + o2w.matrix[1][3];
            const double hz = o2w.matrix[2][0] * head[0] + o2w.matrix[2][1] * head[1] + o2w.matrix[2][2] * head[2] + o2w.matrix[2][3];
            const double dx = camera.matrix[0][3] - hx, dy = camera.matrix[1][3] - hy, dz = camera.matrix[2][3] - hz;
            const double length = std::sqrt(dx * dx + dy * dy + dz * dz);
            double facing = 0.0;
            if (length > 0.0)
                facing = (dx * o2w.matrix[0][2] + dy * o2w.matrix[1][2] + dz * o2w.matrix[2][2]) / length;
            const double ax = static_cast<double>(abovePoint.x - headPoint.x), ay = static_cast<double>(abovePoint.y - headPoint.y);
            std::snprintf(text, sizeof(text), ";head=%ld,%ld;headIn=%d;face=%ld,%ld;faceIn=%d;px10cm=%.2f;facing=%.3f", static_cast<long>(headPoint.x + render.left),
                          static_cast<long>(headPoint.y + render.top), headIn && aboveIn ? 1 : 0, static_cast<long>(facePoint.x + render.left), static_cast<long>(facePoint.y + render.top),
                          faceIn ? 1 : 0, std::sqrt(ax * ax + ay * ay), facing);
            line += text;
        }
        else
            line += ";head=none";
        writeLine(line);
    }

    void describePlainShot(const char *name, const char *extra)
    {
        std::string line = commonFields(name);
        line += extra;
        writeLine(line);
    }

    void takeShot(const char *name) { s_pendingShot = s_directory + "\\" + name; }
}

const std::string &CuiRenderCheck::directory()
{
    if (!s_directoryRead)
    {
        s_directoryRead = true;
        char buffer[MAX_PATH];
        const DWORD length = GetEnvironmentVariableA("SWG_SMOKE_SHOTS", buffer, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
            s_directory = buffer;
    }
    return s_directory;
}

void CuiRenderCheck::reset()
{
    showHidden();
    s_state = 0;
    s_done = false;
    s_loginState = 0;
    s_loginDone = false;
    s_pendingShot.clear();
}

bool CuiRenderCheck::loginStep()
{
    if (s_loginDone || directory().empty())
        return true;
    ++s_loginFrames;
    switch (s_loginState)
    {
    case 0:
        hideCursor();
        s_loginTick = GetTickCount64();
        s_loginFrames = 0;
        s_loginState = 1;
        break;
    case 1:
        if (s_loginFrames < 3 || GetTickCount64() - s_loginTick < kSettleMilliseconds)
            break;
        describePlainShot("w25_login", "");
        takeShot("w25_login");
        s_loginState = 2;
        break;
    default:                                         // the shot was written after the previous frame
        restoreCursor();
        s_loginDone = true;
        return true;
    }
    return false;
}

bool CuiRenderCheck::step(CuiWidget3dObjectListViewer *viewer)
{
    if (s_done || directory().empty())
        return true;
    if (!viewer)
    {
        Log::write("CuiRenderCheck: no viewer on the avatar page");
        s_done = true;
        return true;
    }
    ++s_stateFrames;
    switch (s_state)
    {
    case 0:
    {
        hideCursor();
        s_defaultYaw = viewer->getCameraYaw();
        // the character list window of the avatar page (CodeData listavatars 'pageSelection.back.bg.list')
        UIPage *const root = CuiManager::getRootPage();
        UIBaseObject *const avatarPage = root ? root->GetChild("AvSel") : nullptr;
        UIWidget *const window = avatarPage ? dynamic_cast<UIWidget *>(avatarPage->GetObjectFromPath("pageSelection", TUIWidget)) : nullptr;
        writeLine(std::string("window=") + (window ? rectText(window->GetWorldRect()) : std::string("none")));
        hideAllButBackdrop();
        char extra[32];
        std::snprintf(extra, sizeof(extra), ";hidden=%u", static_cast<unsigned>(s_hiddenPages.size()));
        describePlainShot("w25_backdrop_a", extra);
        takeShot("w25_backdrop_a");
        enterState(1);
        break;
    }
    case 1:                                          // the page without its viewer
        showHidden();
        viewer->SetVisible(false);
        s_hiddenViewer = viewer;
        describePlainShot("w25_page", "");
        takeShot("w25_page");
        enterState(2);
        break;
    case 2:
        showHidden();
        viewer->setCameraYaw(s_defaultYaw, true);
        enterState(3);
        break;
    case 3:
        if (!settled())
            break;
        describeAvatarShot("w25_avatar_a", *viewer);
        takeShot("w25_avatar_a");
        enterState(4);
        break;
    case 4:
        viewer->setCameraYaw(s_defaultYaw + kQuarterTurn, true);
        enterState(5);
        break;
    case 5:
        if (!settled())
            break;
        describeAvatarShot("w25_avatar_b", *viewer);
        takeShot("w25_avatar_b");
        enterState(6);
        break;
    case 6:
        viewer->setCameraYaw(s_defaultYaw + 2.0f * kQuarterTurn, true);
        enterState(7);
        break;
    case 7:
        if (!settled())
            break;
        describeAvatarShot("w25_avatar_c", *viewer);
        takeShot("w25_avatar_c");
        enterState(8);
        break;
    case 8:
        viewer->setCameraYaw(s_defaultYaw, true);
        enterState(9);
        break;
    case 9:
    {
        if (!settled())
            break;
        hideAllButBackdrop();
        char extra[32];
        std::snprintf(extra, sizeof(extra), ";hidden=%u", static_cast<unsigned>(s_hiddenPages.size()));
        describePlainShot("w25_backdrop_b", extra);
        takeShot("w25_backdrop_b");
        enterState(10);
        break;
    }
    default:
        showHidden();
        restoreCursor();
        s_done = true;
        Log::write("CuiRenderCheck: the render check shots are in %s", s_directory.c_str());
        return true;
    }
    return false;
}

void CuiRenderCheck::afterDraw()
{
    if (s_pendingShot.empty())
        return;
    Graphics::setScreenShotFormat(GSSF_bmp);
    Log::write("CuiRenderCheck: screen shot %s (%s)", s_pendingShot.c_str(), Graphics::screenShot(s_pendingShot.c_str()) ? "written" : "failed");
    s_pendingShot.clear();
}
