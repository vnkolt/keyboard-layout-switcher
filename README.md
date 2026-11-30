# Keyboard Layout Switcher

A small command-line tool that cycles keyboard layouts on the **Cinnamon** desktop (X11) with a global hotkey, for example `Super+Space`.

It switches layouts by asking Cinnamon itself over D-Bus. That way the change sticks and the panel indicator stays in sync.

## Why

Since Cinnamon 6.x the shell owns the keyboard layout state. Raw XKB changes (`XkbLockGroup`, `setxkbmap`, `xdotool key ISO_Next_Group`) get reverted within milliseconds. Changing the `current` GSettings key does nothing, because Cinnamon doesn't watch it. The only reliable way to switch is to call Cinnamon's own D-Bus API (`org.Cinnamon.ActivateInputSourceIndex`), and that's what this tool does.

## Requirements

- Linux Mint / Cinnamon running on **X11** (Wayland is not supported)
- A C++17 compiler and CMake ≥ 3.16
- `pkg-config`, GIO (`gio-2.0`) and Xlib (`x11`) development headers

On Debian, Ubuntu or Mint:

```sh
sudo apt install build-essential cmake pkg-config libglib2.0-dev libx11-dev
```

## Build

```sh
./build.sh            # debug build   -> build/debug/keyboard-layout-switcher
./build.sh --release  # release build -> build/release/keyboard-layout-switcher
```

Other options: `--clean` (remove the build directory first), `-j N` (parallel jobs), `--help`.

## Install

```sh
./build.sh --install                          # hotkey Super+Space
./build.sh --install --hotkey Ctrl+Shift_L
```

This builds a release binary, copies it to `~/.local/bin/keyboard-layout-switcher`, and adds `~/.config/autostart/keyboard-layout-switcher.desktop` so the listener starts quietly at every login. No `sudo` is needed. The script prints the command to start the listener right away without logging out.

- `--prefix DIR` installs into `DIR/bin` instead of `~/.local/bin`.
- `--no-autostart` installs the binary only.
- To change the hotkey, run `--install` again with a new `--hotkey`.

To remove it:

```sh
./build.sh --uninstall
```

This stops the running listener and deletes the binary and the autostart entry.

## Usage

```
keyboard-layout-switcher [OPTION]

  -k, --hotkey COMBO  listen for COMBO (default: Super+space)
  -q, --quiet         suppress informational output while listening
  -n, --next          switch to the next layout once and exit
  -l, --list          list layouts and exit
  -h, --help          show this help
```

### Listen for a hotkey (default)

```sh
keyboard-layout-switcher                 # Super+Space
keyboard-layout-switcher -k Ctrl+Alt+k   # custom combo
keyboard-layout-switcher -k Ctrl+Shift+space --quiet
```

Each press switches to the next layout, wrapping around at the end, and prints the layout's name. `--quiet` suppresses the listening message and successful switch notifications; errors are still written to standard error. Holding the key down counts as one press. Press `Ctrl+C` (or send `SIGTERM`) to quit.

### List layouts

```sh
$ keyboard-layout-switcher --list
* 0: English (US) (us)
  1: Russian (engineering, RU) (ru+ruchey_ru)
```

`*` marks the active layout.

### Switch once

```sh
keyboard-layout-switcher --next
```

This is handy if you'd rather bind the key in Cinnamon's own **Keyboard → Shortcuts → Custom Shortcuts** than run a background listener.

## Hotkey syntax

The syntax is `Modifier+Modifier+Key`:

| Modifier | Aliases                     |
|----------|-----------------------------|
| `Ctrl`   | `Control`, `Primary`        |
| `Shift`  |                             |
| `Alt`    | `Mod1`                      |
| `Super`  | `Win`, `Mod4`               |

Modifier names are case-insensitive. The key is an X keysym name, which is case-sensitive: `space`, `k`, `F12`, `Caps_Lock`, `grave` and so on. See `/usr/include/X11/keysymdef.h` and drop the `XK_` prefix, or run `xev` and press the key to see its name.

The hotkey works whether Caps Lock or Num Lock is on or off.

## Run at login

`./build.sh --install` sets this up for you (see [Install](#install)). It writes `~/.config/autostart/keyboard-layout-switcher.desktop`, which Cinnamon runs at login. For example, after `./build.sh --install --hotkey Ctrl+Shift_L`:

```ini
[Desktop Entry]
Type=Application
Name=Keyboard Layout Switcher
Comment=Cycle keyboard layouts with Ctrl+Shift_L
Exec="/home/YOUR_USER/.local/bin/keyboard-layout-switcher" --hotkey Ctrl+Shift_L --quiet
Terminal=false
NoDisplay=true
X-GNOME-Autostart-enabled=true
```

The entry also appears in **Startup Applications**, where you can turn it off without uninstalling.

## Troubleshooting

- **"hotkey is already grabbed by another X client"**: another program, such as a second instance or `xbindkeys`, already owns that combo. Pick another combo or stop the other program.
- **The hotkey does nothing, or Cinnamon reacts to it too**: Cinnamon's window manager registers its shortcuts in a way this tool can't detect, so a combo bound in Cinnamon's **Keyboard → Shortcuts** won't be reported as a conflict. Clear the combo there (for example the default `Super+Space` layout-switch binding) or choose a different one.
- **"cannot open X display"**: you're on Wayland, or `$DISPLAY` isn't set (for example in an SSH session).
- **"cannot connect to the session bus"** or D-Bus errors: Cinnamon isn't running in this session, or `DBUS_SESSION_BUS_ADDRESS` isn't set.
- **"this key does not exist on the current keyboard"**: the keysym has no keycode in your current keymap. Try a different key name.

You can query the Cinnamon D-Bus API yourself:

```sh
gdbus call --session --dest org.Cinnamon --object-path /org/Cinnamon \
    --method org.Cinnamon.GetInputSources
```

## Project layout

```
src/
├── main.cpp                         CLI parsing and the three modes
├── core/
│   ├── IKeyboardLayoutManager.h     desktop-independent backend interface
│   └── inputSource.h                layout description struct
├── backends/cinnamon/
│   └── CinnamonLayoutManager.*      org.Cinnamon D-Bus backend
└── x11/
    └── HotkeyListener.*             global hotkey grab via Xlib
```

### Adding a backend

Each desktop environment owns its layout state differently, so desktop support lives behind `IKeyboardLayoutManager`. To support another desktop such as GNOME or KDE, implement that interface in `src/backends/<desktop>/`, add the files to `CMakeLists.txt`, and choose the backend in `main.cpp`.
