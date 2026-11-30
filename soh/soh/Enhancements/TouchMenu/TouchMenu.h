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

#ifdef __cplusplus
}
#endif

#endif
