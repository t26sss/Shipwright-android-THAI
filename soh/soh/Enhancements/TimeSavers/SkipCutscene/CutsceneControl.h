#pragma once

#include <ship/window/gui/GuiWindow.h>

// THAI: on-screen "Fast-forward" and "Skip" buttons that show up while a cutscene is playing.
// Both work by running extra game updates per frame, so every cutscene command, flag and
// actor still runs exactly as it normally would - the cutscene just finishes sooner.
class CutsceneControlWindow final : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;

    void InitElement() override{};
    void DrawElement() override{};
    void Draw() override;
    void UpdateElement() override{};
};
