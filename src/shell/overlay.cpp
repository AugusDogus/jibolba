#include "overlay.h"
#include "input.h"
#include "options/options.h"
#include <aurora/imgui.h>
#include <deque>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
bool sShowsRate;
std::deque<long long> sShown;       // the pictures of the last second

void DrawRate()
{
    char text[16];
    snprintf(text, sizeof(text), "%zu", sShown.size());
    ImDrawList* list = ImGui::GetForegroundDrawList();
    float size = ImGui::GetIO().DisplaySize.y / 24;
    ImFont* font = ImGui::GetFont();
    ImVec2 at(size * 0.5f, ImGui::GetIO().DisplaySize.y - size * 1.5f);       // the lower left corner, where the buttons for fingers leave room
    list->AddText(font, size, ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 255), text);
    list->AddText(font, size, at, IM_COL32(255, 220, 90, 255), text);
}

// In the coordinates of the window, which are those of ImGui.
void DrawButtons()
{
    ImDrawList* list = ImGui::GetForegroundDrawList();
    for (const touch::Shape& s : input::TouchShapes()) {
        ImVec2 middle(s.x, s.y);
        list->AddCircleFilled(middle, s.radius, s.pressed || s.kind == touch::Shape::kKnob ? IM_COL32(255, 220, 90, 130) : IM_COL32(20, 20, 20, 70));
        list->AddCircle(middle, s.radius, IM_COL32(255, 220, 90, 160), 0, fmaxf(1.5f, s.radius * 0.05f));
        if (!s.label || !*s.label) continue;
        float height = s.radius * (strlen(s.label) > 2 ? 0.6f : 1.0f);
        ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(height, FLT_MAX, 0, s.label);
        list->AddText(ImGui::GetFont(), height, ImVec2(s.x - extent.x / 2, s.y - extent.y / 2), IM_COL32(255, 240, 200, 220), s.label);
    }
}
}

namespace overlay {
void Start() { options::Provide("show_fps", [](const char* value) { sShowsRate = !strcmp(value, "on"); }); }

void Count(long long shown)
{
    sShown.push_back(shown);
    while (sShown.front() <= shown - 1000000000) sShown.pop_front();
}

void Draw()
{
    if (!ImGui::GetCurrentContext()) return;        // headless
    DrawButtons();
    if (sShowsRate) DrawRate();
}
}
