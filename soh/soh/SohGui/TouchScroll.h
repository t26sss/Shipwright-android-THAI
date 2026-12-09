#pragma once

#include <cmath>
#include <imgui.h>
#include <imgui_internal.h>

namespace SohGui {

// THAI: drag a finger to scroll the current child window, for a scrolling child that holds NESTED child windows
// (cards, bordered groups). Menu.cpp has its own TouchDragScroll for the settings column; that one only reacts when the
// finger is directly on the window, so a finger on a card inside it never scrolled anything. This one also counts the
// child windows of the current window.
//
// Call it near the end of the child, right before EndChild(). A drag that starts mostly vertical scrolls (and cancels
// the widget under the finger); a mostly horizontal drag is left to the widgets so sliders still work. The scrollbar
// itself is not touched. A window with nothing to scroll does not claim the drag, so an outer scrolling window can take it.
inline void TouchDragScroll() {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* win = g.CurrentWindow;
    ImGuiIO& io = g.IO;
    static ImGuiID dragWindow = 0;
    static int dragMode = 0;    // 0 = undecided, 1 = scrolling, 2 = leave to widgets
    static int claimedFrame = -1; // the innermost scrolling window is called first and keeps the drag

    if (io.MouseClicked[0] && claimedFrame != g.FrameCount && win->ScrollMax.y > 0.0f &&
        io.MousePos.x < win->InnerRect.Max.x &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        dragWindow = win->ID;
        dragMode = 0;
        claimedFrame = g.FrameCount;
    }
    if (dragWindow != win->ID) {
        return;
    }
    if (!io.MouseDown[0]) {
        dragWindow = 0;
        dragMode = 0;
        return;
    }
    if (dragMode == 0) {
        ImVec2 d = ImGui::GetMouseDragDelta(0, 0.0f);
        if (fabsf(d.x) + fabsf(d.y) < 10.0f) {
            return;
        }
        dragMode = fabsf(d.y) > fabsf(d.x) ? 1 : 2;
        if (dragMode == 1) {
            ImGui::ClearActiveID(); // do not "click" the button/checkbox the finger started on
        }
    }
    if (dragMode == 1) {
        ImGui::SetScrollY(win, win->Scroll.y - io.MouseDelta.y);
    }
}

} // namespace SohGui
