#include "drag.h"

#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <limits.h>

#define CORNER_SIZE 16 // how far from a corner a border still resizes both directions
#define MIN_SIZE 50

// Edges being resized. Corners are a combination of two
enum { LEFT = 1, RIGHT = 2, TOP = 4, BOTTOM = 8 };

static struct {
	Client *client; // NULL when nothing is being dragged
	int edges;      // 0 when moving
	int pointer_x, pointer_y;
	Client start;   // geometry when the drag started
	int min_width, min_height, max_width, max_height;
} drag;

static int edges_at(const Client *client, int x, int y) {
	int width = frame_width(client), height = frame_height(client);
	int edges = 0;

	if (x >= BORDER_WIDTH && x < width - BORDER_WIDTH &&
		y >= BORDER_WIDTH && y < height - BORDER_WIDTH)
		return 0;

	if (x < CORNER_SIZE)
		edges |= LEFT;
	else if (x >= width - CORNER_SIZE)
		edges |= RIGHT;
	if (y < CORNER_SIZE)
		edges |= TOP;
	else if (y >= height - CORNER_SIZE)
		edges |= BOTTOM;
	return edges;
}

static void set_cursor(Client *client, int edges) {
	static const unsigned int shapes[] = {
		[0] = XC_left_ptr,
		[LEFT] = XC_left_side,
		[RIGHT] = XC_right_side,
		[TOP] = XC_top_side,
		[BOTTOM] = XC_bottom_side,
		[TOP | LEFT] = XC_top_left_corner,
		[TOP | RIGHT] = XC_top_right_corner,
		[BOTTOM | LEFT] = XC_bottom_left_corner,
		[BOTTOM | RIGHT] = XC_bottom_right_corner,
	};
	static Cursor cursors[sizeof(shapes) / sizeof(shapes[0])];

	if (!cursors[edges])
		cursors[edges] = XCreateFontCursor(display, shapes[edges]);
	XDefineCursor(display, client->frame, cursors[edges]);
}

static int clamp(int value, int min, int max) {
	if (value > max)
		value = max;
	return value < min ? min : value;
}

// Respect the size limits the application asks for
static void load_size_limits(Window window) {
	XSizeHints hints;
	long supplied;

	drag.min_width = drag.min_height = MIN_SIZE;
	drag.max_width = drag.max_height = INT_MAX;
	if (!XGetWMNormalHints(display, window, &hints, &supplied))
		return;
	if (hints.flags & PMinSize) {
		drag.min_width = clamp(hints.min_width, 1, INT_MAX);
		drag.min_height = clamp(hints.min_height, 1, INT_MAX);
	}
	if (hints.flags & PMaxSize) {
		drag.max_width = clamp(hints.max_width, drag.min_width, INT_MAX);
		drag.max_height = clamp(hints.max_height, drag.min_height, INT_MAX);
	}
}

void drag_start(Client *client, const XButtonEvent *event) {
	int edges = edges_at(client, event->x, event->y);
	if (!edges && event->y >= BORDER_WIDTH + TITLE_BAR_HEIGHT)
		return; // inside the application

	drag.client = client;
	drag.edges = edges;
	drag.pointer_x = event->x_root;
	drag.pointer_y = event->y_root;
	drag.start = *client;
	load_size_limits(client->window);
}

void drag_motion(Client *client, const XMotionEvent *event) {
	if (!drag.client) {
		set_cursor(client, edges_at(client, event->x, event->y));
		return;
	}

	int dx = event->x_root - drag.pointer_x;
	int dy = event->y_root - drag.pointer_y;
	int x = drag.start.x, y = drag.start.y;
	int width = drag.start.width, height = drag.start.height;

	if (!drag.edges) {
		x += dx;
		y += dy;
	}
	if (drag.edges & (LEFT | RIGHT))
		width = clamp(width + (drag.edges & LEFT ? -dx : dx), drag.min_width, drag.max_width);
	if (drag.edges & (TOP | BOTTOM))
		height = clamp(height + (drag.edges & TOP ? -dy : dy), drag.min_height, drag.max_height);

	// Keep the opposite edge in place
	if (drag.edges & LEFT)
		x += drag.start.width - width;
	if (drag.edges & TOP)
		y += drag.start.height - height;

	move_resize_client(drag.client, x, y, width, height);
}

void drag_stop(void) {
	drag.client = NULL;
}

void drag_leave(Client *client) {
	// Applications without a cursor of their own inherit the frame's
	if (!drag.client)
		set_cursor(client, 0);
}

void drag_forget(const Client *client) {
	if (drag.client == client)
		drag.client = NULL;
}
