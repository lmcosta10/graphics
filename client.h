#ifndef CLIENT_H
#define CLIENT_H

#include <X11/Xlib.h>

#define TITLE_BAR_HEIGHT 32
#define BORDER_WIDTH 5 // area around the window that can be dragged to resize it

// An application window, plus the frame (title bar and borders) we put around it
typedef struct Client {
	Window window;
	Window frame;
	Window close_button; // inside the frame, on the right of the title bar
	int x, y;          // position of the frame on the screen
	int width, height; // size of the application window, without the frame
	struct Client *next;
} Client;

extern Display *display;
extern Window root;

void manage_existing_windows(void);
void manage_window(Window window);
void unmanage_client(Client *client);

// Accepts the application window, its frame or its close button. Returns NULL if not managed
Client *find_client(Window window);

// Gives keyboard focus to the client and raises it. NULL means no client is focused
void focus_client(Client *client);

// Asks the application to close the window
void close_client(Client *client);

void draw_close_button(const Client *client);

void move_resize_client(Client *client, int x, int y, int width, int height);

int frame_width(const Client *client);
int frame_height(const Client *client);

unsigned long get_color(const char *name);

#endif
