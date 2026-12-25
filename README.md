# MyWM

MyWM is a fork of Hyprland 0.57.0 for running alongside a Hyprland installation. It keeps the compositor, Lua API, Wayland protocols, and Xwayland support. Its TTY watchdog is `start-mywm` and its IPC client is `mywmctl`.

## Build and run on Arch Linux

Use a C++26 compiler with `#embed` support, CMake 3.30 or newer, Ninja, and the dependencies checked by `CMakeLists.txt`. Both Git submodules must be initialized. Run these commands from the repository root as your regular user.

```sh
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build
ctest --test-dir build -R '^mywm-isolation$' --output-on-failure
```

CMake installs the three MyWM binaries and their assets under `build/local` by default. MyWM loads `${XDG_CONFIG_HOME:-$HOME/.config}/mywm/mywm.lua` and can generate it on first launch. An explicit `--config` takes priority over `MYWM_CONFIG`.

Switch to a free TTY with **Ctrl+Alt+F2**, sign in as your regular user, and run the watchdog.

```sh
~/Projects/MyWM/build/local/bin/start-mywm
```

In the default configuration, **Super+Q** opens Kitty and **Super+M** exits MyWM. Use **Ctrl+Alt+F1** to return to a running Hyprland session on `tty1`. Use the corresponding function key if Hyprland is on another VT.

```sh
/usr/bin/hyprctl instances
~/Projects/MyWM/build/local/bin/mywmctl instances
~/Projects/MyWM/build/local/bin/mywmctl -i 0 version
```

The clients discover their respective instances in `$XDG_RUNTIME_DIR/hypr` and `$XDG_RUNTIME_DIR/mywm`. From a terminal launched by MyWM, `mywmctl` can select the instance using `MYWM_INSTANCE_SIGNATURE`. MyWM keeps the automatic session environment local to its own processes. The optional D-Bus export in `hl.env` and `cursor.sync_gsettings_theme` write to shared user services when explicitly enabled.

To remove the local installation, exit MyWM and remove `~/Projects/MyWM/build/local`. The source checkout and build files can be kept for rebuilding. To remove your MyWM settings and state as well, remove the `mywm` subdirectories under your XDG config, data and cache directories, which default to `~/.config`, `~/.local/share` and `~/.cache`.

## Workspace grid

Each monitor has its own grid. A directional step uses the focused monitor and opens the neighboring cell, creating an empty workspace on demand. Coordinates increase to the right and down. On the monitor owning workspace 1, the first ten numbered workspaces occupy the row from `(0, 0)` to `(9, 0)` when available on that monitor. Numbered shortcuts and workspace rules keep their existing addresses. Scratchpads remain separate from the grid.

| Shortcut | Wheel up | Wheel down |
| --- | --- | --- |
| Super + wheel | Left | Right |
| Super + Shift + wheel | Up | Down |

Change the direction strings passed to `hl.dsp.workspace.grid_move()` in your MyWM Lua config to remap the shortcuts. `binds.scroll_event_delay` controls how often wheel bindings fire. The grid slide moves windows over a fixed background. It uses the `workspacesGrid` animation, which defaults to 200 ms and the `easeOutCubic` curve. During a slide, additional directional commands for that monitor are ignored. Use the normal numbered shortcuts to jump directly to a numbered workspace.

To carry a window between cells, keep **Super + left mouse button** held on the window and use the same wheel shortcuts. The window follows the pointer through each slide. Release the drag to drop the window into the current workspace. A tiled window returns to tiling on drop.

**Super+Tab** opens the workspace overview on the focused monitor. The same wheel shortcuts move across the grid. Click anywhere in a card to open its workspace with normal focus rules, or press **Esc** to return to the active workspace. To move a window, hold **Super + left mouse button** over its preview and release over a destination card. The overview stays open after the drop, and empty cells can be opened or used as drop targets.

Open Kitty with **Super+Q**, go one cell right and open another Kitty. Move down into an empty cell, then go up and left to return to the two windows. While MyWM is running, you can inspect the active cell from another TTY.

```sh
~/Projects/MyWM/build/local/bin/mywmctl -i 0 repl 'local w = hl.get_active_workspace(); print(w.grid_x, w.grid_y)'
```

## Upstream Hyprland

<div align = center>

<img src="https://raw.githubusercontent.com/hyprwm/Hyprland/main/assets/header.svg" width="750" height="300" alt="banner">

<br>

[![Badge Workflow]][Workflow]
[![Badge License]][License] 
![Badge Language] 
[![Badge Pull Requests]][Pull Requests] 
[![Badge Issues]][Issues] 
![Badge Hi Mom]<br>

<br>

Hyprland is a 100% independent, dynamic tiling Wayland compositor that doesn't sacrifice on its looks.

It provides the latest Wayland features, is highly customizable, has all the eyecandy, the most powerful plugins,
easy IPC, much more QoL stuff than other compositors and more...
<br>
<br>

---

**[<kbd> <br> Install <br> </kbd>][Install]** 
**[<kbd> <br> Quick Start <br> </kbd>][Quick Start]** 
**[<kbd> <br> Configure <br> </kbd>][Configure]** 
**[<kbd> <br> Contribute <br> </kbd>][Contribute]**

---

<br>

</div>

# Features

- All of the eyecandy: gradient borders, many types of blur, animations, glow, shadows and much more
- A lot of customization
- 100% independent, no wlroots, no libweston, no kwin, no mutter.
- Custom bezier and spring curves for the best animations
- Powerful plugin support
- Built-in plugin manager
- Tearing support for better gaming performance
- Easily expandable and readable codebase
- Fast and active development
- Not afraid to provide bleeding-edge features
- Config reloaded instantly upon saving
- Global keybinds passed to your apps of choice
- Tiling/pseudotiling/floating/fullscreen windows
- Special workspaces (scratchpads)
- Window groups (tabbed mode)
- Powerful window/monitor/layer rules
- Socket-based IPC
- Native IME and Input Panels Support
- Fully dynamic workspaces
- Extensive layout support
    - Dwindle
    - Scrolling
    - Master
    - Monocle
    - Custom layout with Lua
    - Custom layouts with plugins
- Per Workspace Layouts
- and much more...

<br>
<br>

<div align = center>

# Gallery

<br>

![Preview A]

<br>

![Preview B]

<br>

![Preview C]

<br>
<br>

</div>

# Special Thanks

<br>

**[wlroots]** - *For powering Hyprland in the past*

**[tinywl]** - *For showing how 2 do stuff*

**[Sway]** - *For showing how 2 do stuff the overkill way*

**[Vivarium]** - *For showing how 2 do stuff the simple way*

**[dwl]** - *For showing how 2 do stuff the hacky way*

**[Wayfire]** - *For showing how 2 do some graphics stuff*


<!----------------------------------------------------------------------------->

[Configure]: https://wiki.hypr.land/configuring/
[Stars]: https://starchart.cc/hyprwm/Hyprland
[Hypr]: https://github.com/hyprwm/Hypr

[Pull Requests]: https://github.com/hyprwm/Hyprland/pulls
[Issues]: https://github.com/hyprwm/Hyprland/issues
[Todo]: https://github.com/hyprwm/Hyprland/projects?type=beta

[Contribute]: https://wiki.hypr.land/contributing-and-debugging/
[Install]: https://wiki.hypr.land/getting-started/installation/
[Quick Start]: https://wiki.hypr.land/getting-started/master-tutorial/
[Workflow]: https://github.com/hyprwm/Hyprland/actions/workflows/ci.yaml
[License]: LICENSE


<!----------------------------------{ Thanks }--------------------------------->

[Vivarium]: https://github.com/inclement/vivarium
[WlRoots]: https://gitlab.freedesktop.org/wlroots/wlroots
[Wayfire]: https://github.com/WayfireWM/wayfire
[TinyWl]: https://gitlab.freedesktop.org/wlroots/wlroots/-/blob/master/tinywl/tinywl.c
[Sway]: https://github.com/swaywm/sway
[DWL]: https://codeberg.org/dwl/dwl

<!----------------------------------{ Images }--------------------------------->

[Preview A]: ./assets/prev1.png
[Preview B]: ./assets/prev2.png
[Preview C]: ./assets/prev3.png


<!----------------------------------{ Badges }--------------------------------->

[Badge Workflow]: https://github.com/hyprwm/Hyprland/actions/workflows/ci.yaml/badge.svg

[Badge Issues]: https://img.shields.io/github/issues/hyprwm/Hyprland
[Badge Pull Requests]: https://img.shields.io/github/issues-pr/hyprwm/Hyprland
[Badge Language]: https://img.shields.io/github/languages/top/hyprwm/Hyprland
[Badge License]: https://img.shields.io/github/license/hyprwm/Hyprland
[Badge Lines]: https://img.shields.io/tokei/lines/github/hyprwm/Hyprland
[Badge Hi Mom]: https://img.shields.io/badge/Hi-mom!-ff69b4
