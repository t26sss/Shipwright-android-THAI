#ifndef TOUCH_MENU_H
#define TOUCH_MENU_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// THAI: tap-to-select for the game's own menus (file select, name entry, ...).
// Java forwards a tap while a game menu is on screen; the menu code asks for it here.

// Call every frame from a menu that supports touch. Tells Java to forward taps instead of driving the stick/camera.
void TouchMenu_MarkActive(void);

// Same, for the pause menu: taps are forwarded but the touch controls keep working (drag-to-assign C buttons, etc.).
void TouchMenu_MarkPauseActive(void);

// Returns true once per tap. hx = horizontal offset from screen centre and hy = vertical position from the top, both
// measured in screen heights (so they do not depend on resolution or on widescreen).
bool TouchMenu_ConsumeTap(float* hx, float* hy);

// The HUD buttons shown at the top of the pause screen (A = 0, B = 1, Start = 2). The HUD code reports where it drew
// each one (centre in 4:3 screen units, so it follows the HUD position settings); the pause menu asks which one a
// tap landed on. px/py are in the 2340x1080 reference pixels used by the pause menu touch code.
void TouchMenu_SetHudButton(int id, float centerX, float centerY, float alpha);
bool TouchMenu_HudButtonAt(float px, float py, int* id);
// Ids 3-5 = C-left / C-down / C-right, 6 = the D-pad. Centre of a button in the same reference pixels.
bool TouchMenu_HudButtonPos(int id, float* px, float* py);

// THAI: the "Navi" C-Up prompt. The HUD calls this every frame while the prompt is up (centre in 4:3 screen units), so
// the touch layer can put a tap target on it. It counts as gone a moment after the calls stop.
void TouchMenu_SetNaviPrompt(float centerX, float centerY);

#ifdef __cplusplus
}
#endif

#endif
