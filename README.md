# Pufferfish BSD

OpenBSD with everything optional taken out. No bloat.

- **Memory**: under 150 MB with a window manager running, goal 100 MB.
- **ISO**: console only, under 200 MB. Window managers (cwm, dwm, i3, openbox) come from `pkg_add` during the install.
- **Installer**: a TUI written in shell and dialog.
- **Base**: the latest OpenBSD release, with a stripped-down kernel. amd64, arm64 and i386.

In development: there is no ISO yet, and the numbers above are limits, not measurements.

## Layout

| Path | What it is |
| --- | --- |
| `docs/` | The website: five static pages (home, philosophy, install, desktop, source) and one stylesheet, no build step. GitHub Pages can serve it from `/docs`. |

Pufferfish BSD is not affiliated with the OpenBSD project.
