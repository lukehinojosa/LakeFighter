#include "MenuScenes.h"

#include <cmath>
#include <string>

#include <imgui.h>

#include <engine/Game.h>
#include <engine/SceneManager.h>

#include "../ui/LakeBackdrop.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);

    // A small window in the middle of the screen, sized to its buttons. Focusing it lets a controller drive it.
    bool beginCentredWindow(const char* name, bool& focus)
    {
        ImGui::SetNextWindowPos({ (float)GetScreenWidth() / 2, (float)GetScreenHeight() / 2 + 40.0f }, ImGuiCond_Always, { 0.5f, 0.5f });
        if (focus)
        {
            ImGui::SetNextWindowFocus();
            focus = false;
        }
        return ImGui::Begin(name, nullptr,
                            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                ImGuiWindowFlags_NoSavedSettings);
    }

    void drawCentredText(const char* text, int y, int size, Color color)
    {
        DrawText(text, (GetScreenWidth() - MeasureText(text, size)) / 2, y, size, color);
    }
}

void TitleScene::onEnter()
{
    mFocusMenu = true;
}

void TitleScene::onUpdate(double, double)
{
    if (mInput.menuConfirmPressed())
    {
        switchTo("training", kFade);
    }
}

void TitleScene::onRenderOffscreen()
{
    mCanvas.begin();
    // One pixel every two 60 Hz steps: an even cadence keeps it smooth, where slower pans show each pixel step
    float pan = (float)std::floor(GetTime() * 30.0);
    LakeBackdrop::draw(pan, (float)GetTime());

    const char* title = "LAKE FIGHTER";
    int x = (PixelCanvas::WIDTH - MeasureText(title, 20)) / 2;
    DrawText(title, x + 1, 33, 20, Color{ 40, 30, 60, 255 });
    DrawText(title, x, 32, 20, Color{ 255, 240, 200, 255 });
    const char* prompt = "PRESS START OR ENTER";
    DrawText(prompt, (PixelCanvas::WIDTH - MeasureText(prompt, 10)) / 2, 58, 10, Color{ 255, 230, 190, 255 });
    mCanvas.end();
}

void TitleScene::onDraw2D()
{
    mCanvas.present();
}

void TitleScene::onGui()
{
    if (beginCentredWindow("Title", mFocusMenu))
    {
        if (ImGui::Button("Training", { 160.0f, 0.0f }))
        {
            switchTo("training", kFade);
        }
#ifndef __EMSCRIPTEN__
        if (ImGui::Button("Quit", { 160.0f, 0.0f }))
        {
            requestQuit();
        }
#endif
    }
    ImGui::End();
}

void PauseScene::onEnter()
{
    mFocusMenu = true;
}

void PauseScene::onUpdate(double, double)
{
    if (mInput.pressedThisFrame(Button::Start))
    {
        pop();
    }
}

void PauseScene::onDraw2D()
{
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.5f));
    drawCentredText("Paused", GetScreenHeight() / 2 - 90, 40, RAYWHITE);
    std::string reason = getParameter<std::string>("");
    if (!reason.empty())
    {
        drawCentredText(reason.c_str(), GetScreenHeight() / 2 - 44, 20, { 255, 200, 120, 255 });
    }
}

void PauseScene::onGui()
{
    if (beginCentredWindow("Paused", mFocusMenu))
    {
        if (ImGui::Button("Resume", { 160.0f, 0.0f }))
        {
            pop();
        }
        if (ImGui::Button("Title", { 160.0f, 0.0f }))
        {
            switchTo("title", kFade);
        }
#ifndef __EMSCRIPTEN__
        if (ImGui::Button("Quit", { 160.0f, 0.0f }))
        {
            requestQuit();
        }
#endif
    }
    ImGui::End();
}
