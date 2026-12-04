#ifndef DEMO_WINDOW_H
#define DEMO_WINDOW_H

#include <X11/Xlib.h>

// Icons at the bottom of the screen. Each one opens a window that prints the pointer
// position when a key is pressed

void create_icons(void);

// Opens the window of the clicked icon, or focuses it if it's already open.
// Does nothing if the clicked window isn't an icon
void click_icon(Window clicked);

void handle_demo_event(const XEvent *event); // KeyPress, Expose or ClientMessage

#endif
