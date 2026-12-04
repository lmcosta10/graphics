#include "demo_window.h"

#include "client.h"

#include <X11/cursorfont.h>
#include <stdio.h>
#include <string.h>

#define ICON_WIDTH 80
#define ICON_HEIGHT 60
#define ICON_SPACING 20 // between icons, and between them and the bottom of the screen
#define ICON_COLOR "#d0d0d0"

typedef struct {
	const char *label;
	int x, y;      // where the window opens
	Window icon;
	Window window;
	char text[100];
} Demo;

static Demo demos[] = {
	{.label = "Window 1", .x = 80, .y = 60},
	{.label = "Window 2", .x = 420, .y = 160},
};

#define DEMO_COUNT ((int)(sizeof(demos) / sizeof(demos[0])))

void create_icons(void) {
	int screen = DefaultScreen(display);
	int total_width = DEMO_COUNT * ICON_WIDTH + (DEMO_COUNT - 1) * ICON_SPACING;
	int x = (DisplayWidth(display, screen) - total_width) / 2;
	int y = DisplayHeight(display, screen) - ICON_HEIGHT - ICON_SPACING;

	for (int i = 0; i < DEMO_COUNT; i++) {
		demos[i].icon = XCreateSimpleWindow(display, root, x + i * (ICON_WIDTH + ICON_SPACING), y,
			ICON_WIDTH, ICON_HEIGHT, 0, 0, get_color(ICON_COLOR));
		XSelectInput(display, demos[i].icon, ButtonPressMask | ExposureMask);
		XMapWindow(display, demos[i].icon);
	}
}

static void open_window(Demo *demo) {
	static Cursor cursor = None;
	int screen = DefaultScreen(display);

	demo->text[0] = '\0';
	demo->window = XCreateSimpleWindow(display, root, demo->x, demo->y, 250, 250, 0,
		BlackPixel(display, screen), WhitePixel(display, screen));
	XSelectInput(display, demo->window, KeyPressMask | ExposureMask); // what type of event the server reports to the client

	if (cursor == None)
		cursor = XCreateFontCursor(display, XC_arrow);
	XDefineCursor(display, demo->window, cursor);

	// Ask to be notified when the close button is clicked, instead of being killed:
	// this window belongs to the window manager itself, which would be killed too
	Atom delete_window = XInternAtom(display, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(display, demo->window, &delete_window, 1);

	manage_window(demo->window);
}

void click_icon(Window clicked) {
	for (int i = 0; i < DEMO_COUNT; i++) {
		if (demos[i].icon != clicked)
			continue;
		Client *client = find_client(demos[i].window);
		if (client)
			focus_client(client);
		else
			open_window(&demos[i]);
	}
}

static void draw_icon(const Demo *demo) {
	GC gc = DefaultGC(display, DefaultScreen(display));
	// A small window with its title bar
	XDrawRectangle(display, demo->icon, gc, 25, 10, 30, 22);
	XDrawLine(display, demo->icon, gc, 25, 15, 55, 15);
	XDrawString(display, demo->icon, gc, 16, 48, demo->label, strlen(demo->label));
}

static void draw_text(const Demo *demo) {
	// Clear area in which string is printed, then print new string
	XClearArea(display, demo->window, 100, 85, 0, 20, False);
	XDrawString(display, demo->window, DefaultGC(display, DefaultScreen(display)),
		100, 100, demo->text, strlen(demo->text));
}

void handle_demo_event(const XEvent *event) {
	for (int i = 0; i < DEMO_COUNT; i++) {
		Demo *demo = &demos[i];

		if (event->xany.window == demo->icon && event->type == Expose)
			draw_icon(demo);
		if (event->xany.window != demo->window)
			continue;

		if (event->type == KeyPress) {
			snprintf(demo->text, sizeof(demo->text), "Oi %d %d", event->xkey.x, event->xkey.y);
			draw_text(demo);
		} else if (event->type == Expose) {
			draw_text(demo);
		} else if (event->type == ClientMessage &&
			(Atom)event->xclient.data.l[0] == XInternAtom(display, "WM_DELETE_WINDOW", False)) {
			XDestroyWindow(display, demo->window);
		}
	}
}
