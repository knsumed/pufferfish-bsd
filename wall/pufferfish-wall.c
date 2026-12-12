/*
 * pufferfish-wall: the Pufferfish BSD wallpaper.
 *
 * Paints the root window black and puts the OpenBSD logo, drawn in ASCII,
 * in the middle of the screen. The logo lives in a small window the size of
 * the logo, so the X server keeps only that much (about 0.3 MB) instead of a
 * full-screen picture (8 MB at 1920x1080). Clicks go through it to the root
 * window. The window is kept by the server after this program exits, the way
 * xsetroot keeps its background, so no process stays running.
 *
 * Copyright (c) 2026 The Pufferfish BSD project
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * The logo is the OpenBSD logo of fastfetch (MIT licence,
 * https://github.com/fastfetch-cli/fastfetch).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>

#include "art.h"

#define LEN(a)	(sizeof(a) / sizeof((a)[0]))

static const char *fonts[] = {
	"-misc-fixed-bold-r-normal--15-*-*-*-*-*-iso8859-1",
	"-misc-fixed-medium-r-normal--15-*-*-*-*-*-iso8859-1",
	"fixed",
};

static unsigned long
color(Display *dpy, int scr, const char *name, unsigned long dflt)
{
	XColor c, exact;

	if (XAllocNamedColor(dpy, DefaultColormap(dpy, scr), name, &c, &exact))
		return c.pixel;
	return dflt;
}

/*
 * Wait up to five seconds for a window manager (an EWMH one sets
 * _NET_SUPPORTING_WM_CHECK on the root window), so that the logo goes below
 * the windows the manager creates when it starts.
 */
static void
wait_for_wm(Display *dpy, Window root)
{
	Atom check = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
	struct timespec tick = { 0, 100000000 };
	Atom type;
	int i, format;
	unsigned long n, after;
	unsigned char *data;

	for (i = 0; i < 50; i++) {
		data = NULL;
		if (XGetWindowProperty(dpy, root, check, 0, 1, False, XA_WINDOW,
		    &type, &format, &n, &after, &data) == Success && data) {
			XFree(data);
			if (n == 1)
				return;
		}
		nanosleep(&tick, NULL);
	}
}

/* Kill what an earlier run left in the server, as xsetroot does. */
static void
forget_old(Display *dpy, Window root, Atom prop)
{
	Atom type;
	int format;
	unsigned long n, after;
	unsigned char *data = NULL;

	if (XGetWindowProperty(dpy, root, prop, 0, 1, True, AnyPropertyType,
	    &type, &format, &n, &after, &data) == Success &&
	    type == XA_PIXMAP && format == 32 && n == 1 && data)
		XKillClient(dpy, *(Pixmap *)data);
	if (data)
		XFree(data);
}

static int
widest(const char **lines, int n)
{
	int i, w = 0;

	for (i = 0; i < n; i++)
		if ((int)strlen(lines[i]) > w)
			w = strlen(lines[i]);
	return w;
}

static void
draw(Display *dpy, Drawable d, GC gc, XFontStruct *f, const char **lines,
    int n, int cols, int pw, int y)
{
	int i, cw = f->max_bounds.width;
	int lh = f->ascent + f->descent;
	int x = (pw - cols * cw) / 2;

	for (i = 0; i < n; i++)
		XDrawString(dpy, d, gc, x, y + i * lh + f->ascent,
		    lines[i], strlen(lines[i]));
}

int
main(int argc, char *argv[])
{
	Display *dpy;
	Window root, win;
	XSetWindowAttributes wa;
	XFontStruct *f = NULL;
	Pixmap pix, id;
	GC gc;
	Atom prop;
	unsigned long black, yellow, light;
	unsigned int i;
	int scr, sw, sh, cw, lh, lcols, tcols, pw, ph, gap;

	if (argc > 1) {
		fprintf(stderr, "usage: pufferfish-wall\n");
		return 1;
	}
	if ((dpy = XOpenDisplay(NULL)) == NULL) {
		fprintf(stderr, "pufferfish-wall: cannot open display\n");
		return 1;
	}
	scr = DefaultScreen(dpy);
	root = RootWindow(dpy, scr);
	sw = DisplayWidth(dpy, scr);
	sh = DisplayHeight(dpy, scr);
	prop = XInternAtom(dpy, "_PUFFERFISH_WALL_ID", False);
	forget_old(dpy, root, prop);

	for (i = 0; i < LEN(fonts) && f == NULL; i++)
		f = XLoadQueryFont(dpy, fonts[i]);
	if (f == NULL) {
		fprintf(stderr, "pufferfish-wall: no font\n");
		return 1;
	}

	black = BlackPixel(dpy, scr);
	yellow = color(dpy, scr, "#f2ca30", WhitePixel(dpy, scr));
	light = color(dpy, scr, "#f4f1e4", WhitePixel(dpy, scr));

	XSetWindowBackground(dpy, root, black);
	XClearWindow(dpy, root);
	XFlush(dpy);
	wait_for_wm(dpy, root);

	cw = f->max_bounds.width;
	lh = f->ascent + f->descent;
	gap = 2 * lh;
	lcols = widest(logo, LEN(logo));
	tcols = widest(text, LEN(text));
	pw = (lcols > tcols ? lcols : tcols) * cw;
	ph = (LEN(logo) + LEN(text)) * lh + gap;
	if (pw > sw || ph > sh)
		goto done;		/* a tiny screen: just the black */

	pix = XCreatePixmap(dpy, root, pw, ph, DefaultDepth(dpy, scr));
	gc = XCreateGC(dpy, pix, 0, NULL);
	XSetFont(dpy, gc, f->fid);
	XSetForeground(dpy, gc, black);
	XFillRectangle(dpy, pix, gc, 0, 0, pw, ph);
	XSetForeground(dpy, gc, yellow);
	draw(dpy, pix, gc, f, logo, LEN(logo), lcols, pw, 0);
	XSetForeground(dpy, gc, light);
	draw(dpy, pix, gc, f, text, LEN(text), tcols, pw, LEN(logo) * lh + gap);

	wa.override_redirect = True;
	wa.background_pixmap = pix;
	win = XCreateWindow(dpy, root, (sw - pw) / 2, (sh - ph) / 2, pw, ph,
	    0, CopyFromParent, InputOutput, CopyFromParent,
	    CWOverrideRedirect | CWBackPixmap, &wa);
	/* An empty input shape: clicks fall through to the root window. */
	XShapeCombineRectangles(dpy, win, ShapeInput, 0, 0, NULL, 0,
	    ShapeSet, Unsorted);
	XStoreName(dpy, win, "pufferfish-wall");
	XMapWindow(dpy, win);
	XLowerWindow(dpy, win);
	XFreePixmap(dpy, pix);
	XFreeGC(dpy, gc);

done:
	XFreeFont(dpy, f);
	/* Remember this client's resources, then let the server keep them. */
	id = XCreatePixmap(dpy, root, 1, 1, 1);
	XChangeProperty(dpy, root, prop, XA_PIXMAP, 32, PropModeReplace,
	    (unsigned char *)&id, 1);
	XSetCloseDownMode(dpy, RetainPermanent);
	XCloseDisplay(dpy);
	return 0;
}
