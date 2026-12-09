#pragma once

#include <stdbool.h>

// THAI: touch-friendly (and Thai-capable) replacement for the text-mode "Better Debug Warp Screen".
//
// The stock screen is drawn with the 8x8 GfxPrint font, which cannot show Thai and is not tappable. This overlay is an
// ImGui window drawn while the Select game state is showing the better warp list. The window never touches game state
// itself: it reads a snapshot published by Select_Main and posts requests that Select_Main applies on the game thread.

#ifdef __cplusplus
#include <ship/window/gui/GuiWindow.h>

class TouchSceneSelectWindow final : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;
    ~TouchSceneSelectWindow(){};

    void InitElement() override{};
    void DrawElement() override{};
    void Draw() override;
    void UpdateElement() override{};
};

extern "C" {
#endif

struct SelectContext;

typedef struct {
    int scene;    // >= 0: select this scene (entrance 0)
    int entrance; // >= 0: select this entrance of the current scene
    bool go;
    bool toggleAge;
    bool toggleTime;
    bool toggleMQ;
} TouchSceneSelectRequest;

// Game thread. True when the touch screen should replace the text list (CVar on).
bool TouchSceneSelect_IsEnabled(void);
// Game thread, once per frame while the better warp list is shown.
void TouchSceneSelect_Publish(struct SelectContext* ctx);
// Game thread. Pops the oldest pending request; false when there is none.
bool TouchSceneSelect_PopRequest(TouchSceneSelectRequest* out);
// Game thread, when the select screen is destroyed.
void TouchSceneSelect_Clear(void);

#ifdef __cplusplus
}
#endif
