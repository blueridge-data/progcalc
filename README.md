# progcalc

A programmer's calculator for Linux, written in C++17 and Qt Quick. It works in integers of 8, 16, 32 or 64 bits (signed
or unsigned) and in 32- or 64-bit floats, and shows the result in every base and bit by bit. Bit-field layouts name the
fields of a register, a value can be pinned and compared against, and history and variables are kept between runs.

It runs on Omarchy (Arch, current Qt), Ubuntu 24.04 (Qt 6.4) and Ubuntu 22.04 (Qt 6.2, the oldest supported).

## Themes

Alt+T steps through the color themes while progcalc runs, and Alt+Shift+T steps back; the choice is kept between
runs. The first, System, follows the current Omarchy theme on Omarchy. Elsewhere, such as GNOME on Ubuntu, it uses
neutral greys in the desktop's light or dark, with Ubuntu's accent color from Settings → Appearance.

The others are progcalc's own, the same on every desktop:

| Theme | |
|---|---|
| Nord | as Emacs's nord-theme has it |
| Nord Light | Nord's light background, its colors darkened to read on it |
| Modus Operandi, Modus Vivendi | as Emacs's modus-themes have them |
| Rogue, Rogue Light | the dark and light palettes of the console web app |
| Tomorrow Night, Day, Eighties, Blue and Bright | as Emacs's `color-theme-sanityinc-tomorrow` has them |

Each is a `colors.toml` in Omarchy's format, in `themes/`. They are built into progcalc, and the packages also install
them in `/usr/share/progcalc/themes/`.

To make your own, copy one to `~/.local/share/progcalc/themes/` under a new file name and change its `name` and colors.
progcalc takes it up as soon as it is saved. A file named like a built-in theme takes that theme's place. Each file
says what its colors are for; any left out are mixed from the background and foreground. Besides Omarchy's palette, a
theme gives colors to roles: `top_bar`, `set_bits`, `operators`, `variables`, `negative` and `active_base`. One it
leaves out takes a palette color (orange, cyan, magenta, yellow, red and green), so Omarchy themes work as they are.

```bash
mkdir -p ~/.local/share/progcalc/themes
cp /usr/share/progcalc/themes/tomorrow-night.toml ~/.local/share/progcalc/themes/mine.toml
```

## Building

Everything builds and runs its tests in Docker toolchain containers, so the only thing the host needs is Docker. The
containers are built from `docker/` the first time they are used.

```bash
make            # build and test for Omarchy: build/arch/progcalc
make run        # build, then open the calculator
make all        # build and test on Arch, Ubuntu 24.04 and Ubuntu 22.04
make help       # every target
```

`make ubuntu` and `make ubuntu22` build and test on one Ubuntu; `make format` runs clang-format; `make screenshots`
saves screenshots of the window in `build/screenshots/`.

## Packages

```bash
make package           # Arch package for Omarchy, from committed code
make package-ubuntu    # .deb for Ubuntu 24.04
make package-ubuntu22  # .deb for Ubuntu 22.04
make install           # build the Arch package and install it here (asks for your password)
```

Packages are left in `dist/`. Each Ubuntu release needs its own .deb, as their library names differ. On Ubuntu, install
one with `sudo apt install ./progcalc_0.1.0~ubuntu24.04_amd64.deb`, which pulls in what it needs.

The packages install the calculator as "Programmer Calculator", next to the desktop's own calculator rather than in its
place.

## Running an Ubuntu build on this desktop

An Ubuntu build can be run from its container and draw on the host's display, to see it on that Qt without an Ubuntu
machine. Build it first (`make ubuntu` or `make ubuntu22`), then run one of these from the project folder. For 22.04,
use `progcalc-ubuntu22` and `build/ubuntu22/progcalc` instead.

Through Wayland:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src:ro" -w /src \
  -e HOME=/tmp -e XDG_RUNTIME_DIR=/run/user/$(id -u) \
  -e WAYLAND_DISPLAY=$WAYLAND_DISPLAY \
  -v $XDG_RUNTIME_DIR/$WAYLAND_DISPLAY:/run/user/$(id -u)/$WAYLAND_DISPLAY \
  -e QT_QPA_PLATFORM=wayland -e QT_QUICK_BACKEND=software \
  progcalc-ubuntu build/ubuntu/progcalc
```

Through X11 (XWayland on a Wayland desktop):

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src:ro" -w /src \
  -e HOME=/tmp -e DISPLAY=$DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix:ro \
  -e QT_QPA_PLATFORM=xcb -e QT_QUICK_BACKEND=software \
  progcalc-ubuntu build/ubuntu/progcalc
```

Close the window, or press Ctrl+C, to stop it.

- `-u "$(id -u):$(id -g)"` runs it as you, so the display server lets it connect.
- The display is passed in either as the Wayland socket with `WAYLAND_DISPLAY`, or as the X11 socket folder with
  `DISPLAY`. Where the X server needs an `XAUTHORITY` file, mount that too and set `XAUTHORITY` to it.
- `HOME=/tmp` keeps the container's history and settings inside it, apart from the host's, and gone with `--rm`.
- `QT_QUICK_BACKEND=software` draws without the GPU, which the container can't reach. For the GPU, add
  `--device /dev/dri`; the image may also need Mesa's drivers (`libgl1-mesa-dri`). Untried.

Two harmless messages may show: "runtime directory ... not owned by UID" on Wayland, as Docker makes that folder as
root, and an EGL warning, as the container has no GPU.
