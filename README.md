# X11 window manager

To compile, run:

```
gcc *.c -lX11
```

To run it on display :1 (see Xephyr below), or on another one:

```
./a.out
./a.out :2
```

<h2>Usage</h2>

- Open: click on one of the icons at the bottom of the screen
- Close: click on the X in the title bar
- Focus: click on a window
- Move: drag the title bar
- Resize: drag the borders or corners

<h2>Files</h2>

- `window_manager.c`: startup and event handling
- `client.c`: managed windows, their frames and focus
- `drag.c`: moving and resizing with the mouse
- `demo_window.c`: icons and the example windows they open, which print the pointer position when a key is pressed

<h2>Xephyr</h2>

Creates a nested X server, which is a separate desktop environment running inside a window on your main display

Running it:

```
Xephyr :1 -ac -screen 800x600 &
```

If you receive an error saying "Server is already active for display 1", you can change ":1" to something else (such as ":2"). Remember to change this on the following steps too.

Using it:

Option 1:

Set DISPLAY=:1.

Option 2: in your code:

```
const char *display_name = ":1";
Display* display = XOpenDisplay(display_name);
```
