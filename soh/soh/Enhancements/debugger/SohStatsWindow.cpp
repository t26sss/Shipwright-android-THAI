#include "SohStatsWindow.h"
#include "soh/OTRGlobals.h"
#include "soh/SohGui/ThaiText.h"

void SohStatsWindow::DrawElement() {
    const float framerate = ImGui::GetIO().Framerate;
    const float deltatime = ImGui::GetIO().DeltaTime;
    ImGui::PushFont(OTRGlobals::Instance->fontMonoLarger);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));

#if defined(__ANDROID__)
    ImGui::Text("%s", SohGui::T("Platform: Android"));
#elif defined(__TVOS__)
    ImGui::Text("%s", SohGui::T("Platform: tvOS"));
#elif defined(_WIN32)
    ImGui::Text("%s", SohGui::T("Platform: Windows"));
#elif defined(__IOS__)
    ImGui::Text("%s", SohGui::T("Platform: iOS"));
#elif defined(__APPLE__)
    ImGui::Text("%s", SohGui::T("Platform: macOS"));
#elif defined(__linux__)
    ImGui::Text("%s", SohGui::T("Platform: Linux"));
#else
    ImGui::Text("%s", SohGui::T("Platform: Unknown"));
#endif
    ImGui::Text(SohGui::T("Status: %0.3f ms/frame (%0.1f FPS)"), deltatime * 1000.0f, framerate);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}
