#include "client.h"
#include "demo_window.h"
#include "drag.h"

#include <X11/Xlib.h>
#include <X11/cursorfont.h>
#include <stdio.h>

#define DEFAULT_DISPLAY ":1"

Display *display;
Window root;

static int another_wm_running = 0;

static int on_startup_error(Display *d, XErrorEvent *error) {
	(void)d;
	if (error->error_code == BadAccess)
		another_wm_running = 1;
	return 0;
}

// Xlib's default handler exits the program. Errors are expected here, as an application
// can close its window at any time, including while we are handling it.
static int on_error(Display *d, XErrorEvent *error) {
	char message[100];
	if (error->error_code != BadWindow) {
		XGetErrorText(d, error->error_code, message, sizeof(message));
		fprintf(stderr, "X error: %s (request %d)\n", message, error->request_code);
	}
	return 0;
}

static void on_configure_request(const XConfigureRequestEvent *event) {
	Client *client = find_client(event->window);
	if (client) {
		move_resize_client(client,
			event->value_mask & CWX ? event->x : client->x,
			event->value_mask & CWY ? event->y : client->y,
			event->value_mask & CWWidth ? event->width : client->width,
			event->value_mask & CWHeight ? event->height : client->height);
		return;
	}

	// Not on the screen yet: allow whatever was requested
	XWindowChanges changes = {
		.x = event->x,
		.y = event->y,
		.width = event->width,
		.height = event->height,
		.border_width = event->border_width,
		.sibling = event->above,
		.stack_mode = event->detail,
	};
	XConfigureWindow(display, event->window, event->value_mask, &changes);
}

static void on_button_press(const XButtonEvent *event) {
	Client *client = find_client(event->window);
	if (client) {
		focus_client(client);
		if (event->window == client->frame && event->button == Button1)
			drag_start(client, event);
	} else if (event->button == Button1) {
		click_icon(event->window);
	}
	// Hand over the click to the application, if it was intercepted
	XAllowEvents(display, ReplayPointer, event->time);
}

static void on_button_release(const XButtonEvent *event) {
	if (event->button != Button1)
		return;
	drag_stop();

	// Releasing the mouse outside the close button cancels the click
	Client *client = find_client(event->window);
	if (client && event->window == client->close_button &&
		event->x >= 0 && event->x < TITLE_BAR_HEIGHT &&
		event->y >= 0 && event->y < TITLE_BAR_HEIGHT)
		close_client(client);
}

static void on_motion(XEvent *event) {
	// Skip to the most recent position, so that the window doesn't lag behind the pointer
	XEvent next;
	while (XPending(display)) {
		XPeekEvent(display, &next);
		if (next.type != MotionNotify || next.xmotion.window != event->xmotion.window)
			break;
		XNextEvent(display, event);
	}

	Client *client = find_client(event->xmotion.window);
	if (client)
		drag_motion(client, &event->xmotion);
}

static void on_window_gone(Window window) {
	Client *client = find_client(window);
	if (client && client->window == window) {
		drag_forget(client);
		unmanage_client(client);
	}
}

static void handle_event(XEvent *event) {
	Client *client;

	switch (event->type) {
	case MapRequest:
		XAddToSaveSet(display, event->xmaprequest.window); // keep it alive if we exit
		manage_window(event->xmaprequest.window);
		break;
	case ConfigureRequest:
		on_configure_request(&event->xconfigurerequest);
		break;
	case UnmapNotify:
		// Putting a visible window in a frame also unmaps it, but that is reported to the root
		if (event->xunmap.event != root)
			on_window_gone(event->xunmap.window);
		break;
	case DestroyNotify:
		on_window_gone(event->xdestroywindow.window);
		break;
	case ButtonPress:
		on_button_press(&event->xbutton);
		break;
	case ButtonRelease:
		on_button_release(&event->xbutton);
		break;
	case MotionNotify:
		on_motion(event);
		break;
	case LeaveNotify:
		client = find_client(event->xcrossing.window);
		if (client)
			drag_leave(client);
		break;
	case Expose:
		client = find_client(event->xexpose.window);
		if (client && event->xexpose.window == client->close_button)
			draw_close_button(client);
		else
			handle_demo_event(event);
		break;
	case KeyPress:
	case ClientMessage:
		handle_demo_event(event);
		break;
	}
}

int main(int argc, char **argv) {
	const char *display_name = argc > 1 ? argv[1] : DEFAULT_DISPLAY;
	display = XOpenDisplay(display_name);
	if (!display) {
		fprintf(stderr, "Could not open display %s\n", display_name);
		return 1;
	}
	root = DefaultRootWindow(display);

	// Intercept requests from apps to X server. Only one program at a time can do this
	XSetErrorHandler(on_startup_error);
	XSelectInput(display, root, SubstructureRedirectMask | SubstructureNotifyMask);
	XSync(display, False); // flush request
	if (another_wm_running) {
		fprintf(stderr, "Another window manager is already running on %s\n", display_name);
		XCloseDisplay(display);
		return 1;
	}
	XSetErrorHandler(on_error);

	XDefineCursor(display, root, XCreateFontCursor(display, XC_left_ptr));
	manage_existing_windows();
	create_icons();

	XEvent event;
	for (;;) {
		XNextEvent(display, &event);
		handle_event(&event);
	}
}
