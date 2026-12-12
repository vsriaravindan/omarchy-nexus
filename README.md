# Nexus

![Nexus — the Appearance sector](assets/nexus.png)

Nexus is a futuristic control center for the Omarchy desktop: one window for
every setting that otherwise lives across the Omarchy menu, `omarchy` CLI,
Hyprland, NetworkManager, PipeWire and the shell — plus a live editor for every
Hyprland shortcut. It follows the active Omarchy theme live — the accent, the palette, and Hyprland's window rounding — and it is
driven from the keyboard first.

Built as a native Qt Quick app, like Omarchy's own apps: C++ owns state and
processes, QML owns layout and interaction. Text uses the theme's light
foreground at near-full opacity, so labels, descriptions, dialogs and hints stay
bright on dark wallpapers; group captions use the accent.

## Sectors

| Sector | What is in it |
| --- | --- |
| **Appearance** | Theme, wallpaper (next or picker), monospace font, bar position and material, bar visibility, dock position and auto-hide, text size, window corners |
| **Display** | Brightness, internal display, mirroring, night-light warmth, active outputs, monitor layout editor |
| **Input** | Current layout, next layout, keyboard setup, input methods, input config, and a read-only Omarchy keybindings list |
| **Keyboard** | Live shortcut browser, reassign any editable chord, reset one or all, and add custom command shortcuts |
| **Network** | Wi-Fi radio, active network, in-app network scan and join, DNS provider, Bluetooth power, connected devices |
| **Sound** | Output volume, mute, output device, microphone mute, input device |
| **Power** | Power profile, battery, stay-awake, idle screensaver/screen-off timers, optional idle display-off/suspend/shutdown, manual screensaver/suspend and session actions |
| **System** | Update state, updater, package channel, browser, terminal, editor, agent, language, time zone |
| **Security** | Lock now, enrolled fingerprints, privilege prompt, lock-screen auth, firewall, disk encryption |
| **About** | Machine, CPU, GPU, memory, storage, kernel, Omarchy version, session, theme, and a copyable system report |

![Joining a wireless network without leaving Nexus](assets/wifi.png)

![Idle timers and the optional idle power action](assets/idle.png)

![Editing Omarchy shortcuts in Nexus](assets/keyboard.png)

Everything is live: the window re-reads the machine after an action and when it
regains focus, and the header shows battery, Wi-Fi, volume, update and time.

## Idle and power actions

- **Screensaver after** and **Screen off & lock after** drive Omarchy's own idle
  service (`idle.screensaver` and `idle.lock` in `shell.json`). Both also accept
  **Never**, so either can be turned off independently.
- **Power action after idle** is a separate Nexus shell service. It can turn the
  display off, suspend, shut down, or do nothing, after its own delay. Hibernate
  appears only when Omarchy's `omarchy-hibernation-available` check passes; this
  laptop uses zram only, so the app says hibernate is unavailable.
- The idle service respects **Stay awake** and applications' idle inhibitors.
  Shut down asks for confirmation when selected, then runs automatically after
  the delay.
- Automation is **off by default**. Nexus never enables an idle action by
  itself.
- Two user files hold the state: `~/.config/omarchy/shell.json` for Omarchy's
  native `idle.lock` / `idle.screensaver`, and `~/.config/nexus/idle.json` for
  the Nexus power action (`action`, `seconds`, `enabled`).

## Keyboard shortcuts

**Keyboard → Keyboard shortcuts** opens the live editor. It reads the effective
bindings from Omarchy's Hyprland config, including your own.

- **Enter** captures a new chord for the selected binding. **R** resets that one,
  **N** (or **A**) adds a custom command shortcut, and **Reset all** returns
  every Nexus change to Omarchy's defaults.
- Every edit lives in a marked `nexus-managed-shortcuts` block at the end of
  `~/.config/hypr/bindings.lua`; Nexus replaces only that block and preserves the
  rest of the file. Metadata lives in `~/.config/nexus/keybindings.json`.
- Before the first write Nexus copies `bindings.lua` to
  `bindings.lua.bak.nexus`.
- After every write Nexus runs `hyprctl reload` and `hyprctl configerrors`. If
  Hyprland rejects the block, both files are restored and the error is shown.
- Commands run exactly as written. Prefix GUI programs with `uwsm-app --`.
- Conflicts are refused: a chord already used by another action must be freed
  first.
- Omarchy actions defined as Lua functions (universal clipboard, zoom, direct
  input) are rebound by borrowing the original default file, not by copying its
  code.
- Chords shared by more than one action show **SHARED**; moving one unbinds the
  others until **Reset all**. Press/release hold bindings are read-only.
- **Reset all** removes only Nexus overrides and custom shortcuts. Other
  bindings in `bindings.lua`, including personal ones, stay untouched.
- The Input sector's **Omarchy keybindings** action still opens Omarchy's own
  read-only list.

## Nexus controls

| Key | Action |
| --- | --- |
| `↑` `↓` / `J` `K` | Move between controls |
| `←` `→` / `H` `L` | Change the selected value |
| `Enter` / `Space` | Apply, open, or toggle |
| `Tab` / `Shift+Tab` | Next or previous sector |
| `/` or `Ctrl+F` | Search every control |
| `?` | Show the full keyboard map |
| `Ctrl+R` | Re-read the machine |
| `Esc` | Clear search / close an overlay |
| `Y` | Confirm a dangerous action |
| `Ctrl+Q` | Quit Nexus |

## Build and install

Nexus needs the Qt 6 stack and, of course, Omarchy.

```sh
bin/build      # qmake6 + make into build/nexus
bin/test       # Qt Test suite, offscreen
bin/install    # makepkg -fsi + the top-panel launcher
```

Or manually:

```sh
cd pkgbuild
makepkg -fsi
```

After installation, Nexus appears in the Omarchy app launcher (`Super + Space`).

### Top-panel launcher

The bar widget ships in `plugin/sri.nexus`. Install it into the user's shell
plugin directory and put it on the bar:

```sh
bin/install-panel
```

That validates the plugin, enables it, and moves it before `omarchy.power`,
so a cyan gear sits next to the power controls. Left-click opens (or raises)
Nexus; right-click opens the Omarchy menu. It also installs the idle power
service and creates `~/.config/nexus/idle.json`; if a newly added service needs
mounting, it restarts the shell once. Running it twice is harmless.

The widget is for Omarchy's Quickshell bar. The app itself also runs on older
Omarchy releases; only the panel entry is version-specific.

### Removing it

```sh
sudo pacman -Rns nexus
rm -rf ~/.config/omarchy/plugins/sri.nexus
omarchy plugin disable sri.nexus     # removes it from the bar
```

## Notes

- Nexus writes only the user config files described above: the idle timers in
  `shell.json`, `~/.config/nexus/idle.json`, its marked block in
  `bindings.lua`, and `~/.config/nexus/keybindings.json`. Every other control
  runs a documented Omarchy CLI command or a standard Linux tool (`hyprctl`,
  `pw-dump`, `wpctl`, `nmcli`, `bluetoothctl`, `brightnessctl`, `timedatectl`).
- Changing DNS or the language can require authentication; Omarchy's polkit
  agent puts the prompt on screen. Switching the package channel opens a
  floating terminal because it needs `sudo`.
- Updates open in a terminal (`omarchy update`) so the interactive steps stay
  visible.
- Wi-Fi secrets are handed to `nmcli` directly and never stored by Nexus.
- Theme, font and language changes are re-read live by the app, so the window
  re-themes itself without a restart.

## License

MIT. The theme watcher, translator and project layout follow Omarchy's app
templates and Omacut (MIT, David Heinemeier Hansson). See `LICENSE`.
