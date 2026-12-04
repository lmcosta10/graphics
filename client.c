#include "client.h"

#include <stdlib.h>

#define FOCUSED_COLOR "#3b6ea5"
#define UNFOCUSED_COLOR "#8a8a8a"
#define CLOSE_BUTTON_COLOR "#e06c6c"

static Client *clients = NULL; // most recently focused first
static Client *focused = NULL;

int frame_width(const Client *client) {
	return client->width + 2 * BORDER_WIDTH;
}

int frame_height(const Client *client) {
	return client->height + TITLE_BAR_HEIGHT + 2 * BORDER_WIDTH;
}

Client *find_client(Window window) {
	for (Client *client = clients; client; client = client->next) {
		if (client->window == window || client->frame == window || client->close_button == window)
			return client;
	}
	return NULL;
}

static void remove_from_list(Client *client) {
	Client **link = &clients;
	while (*link && *link != client)
		link = &(*link)->next;
	if (*link)
		*link = client->next;
}

unsigned long get_color(const char *name) {
	int screen = DefaultScreen(display);
	XColor color, exact;
	if (XAllocNamedColor(display, DefaultColormap(display, screen), name, &color, &exact))
		return color.pixel;
	return WhitePixel(display, screen);
}

static void set_frame_color(Client *client, const char *name) {
	XSetWindowBackground(display, client->frame, get_color(name));
	XClearWindow(display, client->frame);
}

void draw_close_button(const Client *client) {
	GC gc = DefaultGC(display, DefaultScreen(display));
	int start = TITLE_BAR_HEIGHT / 2 - 5, end = TITLE_BAR_HEIGHT / 2 + 5;
	XDrawLine(display, client->close_button, gc, start, start, end, end);
	XDrawLine(display, client->close_button, gc, start, end, end, start);
}

// Clicks inside an application normally go only to that application. While it is
// unfocused, we intercept them, so that a click can focus it. GrabModeSync holds the
// click until XAllowEvents (see window_manager.c) hands it over to the application.
static void intercept_clicks(Client *client) {
	XGrabButton(display, AnyButton, AnyModifier, client->window, False,
		ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);
}

void focus_client(Client *client) {
	if (focused && focused != client) {
		intercept_clicks(focused);
		set_frame_color(focused, UNFOCUSED_COLOR);
	}
	focused = client;

	if (!client) {
		XSetInputFocus(display, root, RevertToPointerRoot, CurrentTime);
		return;
	}

	remove_from_list(client);
	client->next = clients;
	clients = client;

	XUngrabButton(display, AnyButton, AnyModifier, client->window);
	set_frame_color(client, FOCUSED_COLOR);
	XRaiseWindow(display, client->frame);
	XSetInputFocus(display, client->window, RevertToPointerRoot, CurrentTime);
}

void move_resize_client(Client *client, int x, int y, int width, int height) {
	client->x = x;
	client->y = y;
	client->width = width;
	client->height = height;
	XMoveResizeWindow(display, client->frame, x, y, frame_width(client), frame_height(client));
	XResizeWindow(display, client->window, width, height);
	XMoveWindow(display, client->close_button,
		frame_width(client) - BORDER_WIDTH - TITLE_BAR_HEIGHT, BORDER_WIDTH);

	// Moving the frame doesn't notify the application, as its position inside the frame
	// is the same. Tell it where it is on the screen, so that it opens menus in the right place.
	XEvent event = {0};
	event.xconfigure.type = ConfigureNotify;
	event.xconfigure.event = client->window;
	event.xconfigure.window = client->window;
	event.xconfigure.x = x + BORDER_WIDTH;
	event.xconfigure.y = y + BORDER_WIDTH + TITLE_BAR_HEIGHT;
	event.xconfigure.width = width;
	event.xconfigure.height = height;
	event.xconfigure.above = None;
	XSendEvent(display, client->window, False, StructureNotifyMask, &event);
}

void manage_window(Window window) {
	XWindowAttributes attributes;
	if (find_client(window) || !XGetWindowAttributes(display, window, &attributes))
		return;

	Client *client = calloc(1, sizeof(Client));
	if (!client)
		return;
	client->window = window;
	client->x = attributes.x;
	client->y = attributes.y;
	client->width = attributes.width;
	client->height = attributes.height;

	client->frame = XCreateSimpleWindow(display, root, client->x, client->y,
		frame_width(client), frame_height(client), 0, 0, 0);
	XSelectInput(display, client->frame,
		SubstructureRedirectMask | SubstructureNotifyMask |
		ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask);

	// Square, as tall as the title bar. Positioned by move_resize_client
	client->close_button = XCreateSimpleWindow(display, client->frame, 0, 0,
		TITLE_BAR_HEIGHT, TITLE_BAR_HEIGHT, 0, 0, get_color(CLOSE_BUTTON_COLOR));
	XSelectInput(display, client->close_button, ButtonPressMask | ButtonReleaseMask | ExposureMask);
	XMapWindow(display, client->close_button);

	XSetWindowBorderWidth(display, window, 0);
	XReparentWindow(display, window, client->frame, BORDER_WIDTH, BORDER_WIDTH + TITLE_BAR_HEIGHT);
	XMapWindow(display, window);
	XMapWindow(display, client->frame);

	client->next = clients;
	clients = client;
	move_resize_client(client, client->x, client->y, client->width, client->height);
	focus_client(client);
}

void unmanage_client(Client *client) {
	remove_from_list(client);

	// The application window must leave the frame first, or it would be destroyed too.
	// If it no longer exists, these requests fail with BadWindow, which is ignored.
	XUngrabButton(display, AnyButton, AnyModifier, client->window);
	XReparentWindow(display, client->window, root, client->x, client->y);
	XRemoveFromSaveSet(display, client->window);
	XDestroyWindow(display, client->frame);

	if (focused == client) {
		focused = NULL;
		focus_client(clients);
	}
	free(client);
}

void close_client(Client *client) {
	Atom delete_window = XInternAtom(display, "WM_DELETE_WINDOW", False);
	Atom *protocols;
	int count, can_ask = 0;

	if (XGetWMProtocols(display, client->window, &protocols, &count)) {
		for (int i = 0; i < count; i++) {
			if (protocols[i] == delete_window)
				can_ask = 1;
		}
		XFree(protocols);
	}
	if (!can_ask) {
		XKillClient(display, client->window);
		return;
	}

	// Let the application close the window itself, e.g. after asking to save changes
	XEvent event = {0};
	event.xclient.type = ClientMessage;
	event.xclient.window = client->window;
	event.xclient.message_type = XInternAtom(display, "WM_PROTOCOLS", False);
	event.xclient.format = 32;
	event.xclient.data.l[0] = delete_window;
	event.xclient.data.l[1] = CurrentTime;
	XSendEvent(display, client->window, False, NoEventMask, &event);
}

void manage_existing_windows(void) {
	Window root_return, parent_return, *windows;
	unsigned int count;
	if (!XQueryTree(display, root, &root_return, &parent_return, &windows, &count))
		return;

	for (unsigned int i = 0; i < count; i++) {
		XWindowAttributes attributes;
		// override_redirect: menus, tooltips etc., which ask not to be managed
		if (XGetWindowAttributes(display, windows[i], &attributes) &&
			!attributes.override_redirect && attributes.map_state == IsViewable) {
			XAddToSaveSet(display, windows[i]);
			manage_window(windows[i]);
		}
	}
	if (windows)
		XFree(windows);
}
