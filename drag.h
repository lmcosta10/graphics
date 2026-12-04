#ifndef DRAG_H
#define DRAG_H

#include "client.h"

// Moving (title bar) and resizing (borders) windows with the mouse

void drag_start(Client *client, const XButtonEvent *event);
void drag_motion(Client *client, const XMotionEvent *event);
void drag_stop(void);

// The pointer left the frame's own area (e.g. it's now over the application)
void drag_leave(Client *client);

// Must be called before the client is freed
void drag_forget(const Client *client);

#endif
