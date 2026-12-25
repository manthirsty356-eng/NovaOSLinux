# NOVA OS :: Linux Edition (x86)

An x86 Linux-based rebuild of the NOVA OS project: same boot banner,
command set and "evidence-based status" philosophy as the original
custom-ARM64-kernel NOVA OS, but running on a minimal Linux kernel so
it's trivial to boot in QEMU - including inside the **Limbo** PC
emulator app, which is itself a QEMU front-end.

It now has a real **windowed desktop**: **novadesk** draws straight
onto the Linux framebuffer (no X11/Wayland, no compositor from
anyone else - `external/package/novadesk/src/wm.h` is a small
hand-written one) but gives you actual overlapping windows you can
drag by the titlebar, raise by clicking, and close with the red X -
not just one full-screen app at a time. A bottom **dock** launches or
raises each app; the grid-icon **Apps** launcher opens the same list
with bigger labeled icons, closer to a phone/tablet app grid. See
`docs/screenshots/` for exactly what it renders (these are
pixel-identical to what boots - see "Why this is source, not a
finished .iso" below).

![idle desktop](docs/screenshots/novadesk_idle.png)
![overlapping windows](docs/screenshots/novadesk_windows.png)
![apps launcher grid](docs/screenshots/novadesk_apps.png)

The **Files** window is a small graphical file manager: browse
directories, pick any file with the executable bit set and it runs
right there (the Linux equivalent of double-clicking a program in a
file manager - see the note on ".exe" below), or pick an image and
set it as the desktop wallpaper. **Settings** shows your live network
status and lets you renew it or jump straight to a gallery of 6
built-in default wallpapers. **Store** is a visual catalog of what's
actually installed in this build (no package manager behind it - see
"The Store window" below). **About** is a small static info panel.
**Browser** is the one app that is *not* a window - it's a real web
browser (`links -g`) that takes over the whole screen, since
compositing another program's own graphics into a sub-rectangle isn't
something this hand-rolled window manager can do (see the note under
"Running it" below). Three background services also run on boot: SSH
(so you can log in remotely), automatic time sync, and the usual
HTTPS/curl networking.

![file manager window](docs/screenshots/novadesk_files.png)
![image preview / set wallpaper](docs/screenshots/novadesk_preview.png)
![settings window](docs/screenshots/novadesk_settings.png)

## Why this is source, not a finished .iso

This was built in a sandboxed workspace that has no internet access,
no kernel source tree, and no copy of QEMU/Buildroot/a real `/dev/fb0`
locally - so it cannot download a Linux kernel, cross toolchain, or
run a build, and can't boot-test the result itself. What *is* here
has been written and, where testable offline, verified:

- `external/package/novash/src/novash.c` - the custom shell/console.
  Compiles clean and was run interactively in this sandbox (`status`,
  `calc`, `uname`, `uptime`, `help` all verified working; `netcheck`/
  the network check in `status` correctly report FAIL here because
  this sandbox itself has no outbound network - that's the
  evidence-based design working as intended, not a bug).
- `external/package/novadesk/src/novadesk.c` - the graphical desktop,
  including the window manager, Files screen and wallpaper picker.
  Its drawing code (`render.h`/`scene.h`/`scene_files.h`/`wm.h`/etc.)
  is backend-agnostic, so it's shared byte-for-byte with offline test
  programs (`novadesk_test.c`, `image_test.c`) that render the same
  scenes - including several windows open and overlapping at once,
  one of them moved to simulate "after a drag" - to plain memory and
  dump them as images instead of writing to `/dev/fb0`. That's how
  `docs/screenshots/*.png` were produced, and how real bugs were
  caught and fixed before this reached you rather than after you'd
  booted it: a font-table indexing mistake that garbled every letter,
  a struct-assignment type error the compiler itself caught, and (in
  this round) getting the windowed desktop's click-dispatch and
  drag-vs-click edge-detection right before ever seeing it move.
- `external/package/novadesk/src/wm.h` - the window manager itself:
  raising/focusing, dragging (mouse-down-on-titlebar → move → mouse-up
  ends the drag), closing, and z-ordered compositing of each window's
  own small content canvas onto the screen. Pure logic with no device
  dependencies, so it's exercised directly (not just via novadesk.c)
  by the test harness, including a scene with three windows open and
  overlapping and one deliberately repositioned to prove the chrome
  and blit math isn't just correct at the default layout (see
  `docs/screenshots/novadesk_windows.png`).
- `external/package/novadesk/src/image.h` - the BMP loader/writer
  behind "Set as Wallpaper". Verified against **real** BMP files
  written by Python's Pillow (not by this same code, so it's an
  independent check): pixel values, row order and the 4-byte row
  padding all decode correctly, and a save→reload round-trip of a
  synthetic 50x37 image came back with zero mismatched pixels, which
  Pillow also opened successfully on its own. The 6 bundled default
  wallpapers (`root/Pictures/defaults/wallpaper{1..6}.bmp`) were
  converted from your uploaded photos with Pillow and all 6 were
  independently verified to decode correctly through this same
  loader; one was also visually spot-checked (rendered to PNG) to
  confirm correct orientation and colors.
- `external/package/novadesk/src/net_info.h` - reads the primary
  IPv4 address straight from the kernel via `getifaddrs()` (no
  shelling out to `ip`/`ifconfig`). Compiled and run standalone in
  this sandbox; correctly found and formatted this sandbox's own
  `eth0` address.
- `external/package/novadesk/src/scene_settings.h` - the Settings
  screen (network line, Renew Network / Default Wallpapers buttons).
  Shares its button/hit-test helpers with the Files screen; rendered
  through the same offline PPM harness as everything else (see
  `docs/screenshots/novadesk_settings.png`).
- `novadesk.c` itself (the real `/dev/fb0` + mouse + VT-switch +
  fork/exec target) compiles clean with no warnings, but hasn't run
  against real framebuffer/mouse hardware or actually invoked
  `img2wallpaper`/run a child program, since none of that exists in
  this sandbox.
- The **Browser** icon (`run_browser()` in `novadesk.c`) launches
  `links -g` - this is a well-known, real program (Links' framebuffer
  graphics mode doesn't need X11, same reasoning as novadesk itself),
  but it could not be installed or exercised here, so treat it as
  unverified until you've actually booted it. If it doesn't appear in
  `make menuconfig`'s package list for your Buildroot version, search
  for "links" there directly.
- **Services** (`dropbear` SSH, `openntpd` time sync): these are
  Buildroot packages used exactly as documented, each installing its
  own init script automatically - nothing custom to verify beyond the
  package names resolving in your Buildroot version's menuconfig.
- A complete Buildroot "external tree" (package definitions, defconfig,
  kernel config fragment, rootfs overlay, GRUB/ISO config) that
  assembles novash + novadesk into a bootable x86_64 Linux system.

You'll need to run the actual Buildroot build on a machine with
internet access (your PC, a cloud VM, WSL2, etc. - any regular
x86_64 Linux machine with a few GB free works). That's a known-good,
very standard way to produce a custom Linux: Buildroot itself is
widely used for exactly this.

## Easiest option: let GitHub build it for you, for free

This repo includes `.github/workflows/build.yml`, which runs the
exact build below on GitHub's own servers instead of yours:

1. Push this folder to a new GitHub repo (public or private - either
   works with GitHub Actions' free tier).
2. Open the **Actions** tab. The workflow runs automatically on
   push, or click **Run workflow** to trigger it by hand.
3. It takes roughly 1-2 hours (building a full toolchain + kernel
   from scratch). When it's green, open the finished run and download
   the **novaos-iso** artifact - that's `novaos.iso`, ready for Limbo.
4. If it goes red instead, download the **build-logs-on-failure**
   artifact it also uploads - that's Buildroot's own build log for
   whatever step broke, almost always a config-symbol mismatch for
   the Buildroot version GitHub's runner happened to fetch (see the
   note on that just below).

No local machine, no install, nothing to configure beyond pushing the
repo. If you'd rather build it yourself locally instead, here's the
same process by hand:

## Build steps (on a machine with internet)

```sh
git clone https://git.buildroot.net/buildroot
cd buildroot
# copy (or symlink) the novaos-linux/external folder from this bundle
# next to wherever you cloned buildroot, e.g.:
cp -r /path/to/novaos-linux/external /path/to/novaos-external

make BR2_EXTERNAL=/path/to/novaos-external novaos_x86_defconfig
make menuconfig   # optional: confirm/fix any renamed options, see note below
make              # first build takes a while - it's compiling a full toolchain + kernel
```

If `novaos_x86_defconfig` errors on an unrecognized option (Buildroot
renames a handful of config symbols between releases), open
`make menuconfig` and enable the equivalent by hand:

- Target Architecture: `x86_64`
- Kernel: build a Linux kernel, "x86_64" defconfig, produce a bzImage
- Filesystem images: cpio (gzip) + ext2
- Bootloaders: GRUB2, PC/BIOS + x86_64 EFI
- Target packages → Networking: `openssl`, `ca-certificates`, `curl`,
  `iputils`, `dhcpcd`
- Target packages → Graphics/Libraries & Multimedia: `netpbm`,
  `jpeg`, `libpng`, `giflib` (these back `img2wallpaper`'s image
  conversion in the Files screen)
- Target packages → Networking applications: `links` (the Browser
  icon), `dropbear` (SSH server), `openntpd` (time sync)
- Target packages → System tools / target root password: set the
  root password to something you'll remember (the defconfig sets
  `novaos` - see the security note below)
- Kernel config → make sure framebuffer (`FB`, `FB_VESA`, `FB_EFI`,
  `FRAMEBUFFER_CONSOLE`), the Bochs DRM driver (`DRM_BOCHS`,
  `DRM_FBDEV_EMULATION`) and PS/2 mouse support (`SERIO_I8042`,
  `MOUSE_PS2`, `INPUT_MOUSEDEV`, `INPUT_MOUSEDEV_PSAUX`) are all
  built in - `board/novaos/kernel.fragment` lists exactly these and
  is wired in via `BR2_LINUX_KERNEL_CONFIG_FRAGMENT_FILES`, but merge
  warnings during `make linux-menuconfig` can still happen between
  kernel versions.
- Under "External options", both `novash (NOVA OS shell)` and
  `novadesk (NOVA OS framebuffer desktop)` should already show up
  and be enabled.

When the build finishes, you'll have (paths relative to `buildroot/`):

- `output/images/bzImage` - the kernel
- `output/images/rootfs.cpio.gz` - the initramfs with novash as init
- `output/images/novaos.iso` - a bootable ISO (if `genimage`/GRUB
  steps completed), the easiest thing to hand to Limbo directly

## Testing on your PC first with QEMU

```sh
qemu-system-x86_64 -m 512 -kernel output/images/bzImage \
    -initrd output/images/rootfs.cpio.gz \
    -append "console=ttyS0" -nographic
```

or, with the ISO - this is the one that shows the GUI, since the
`-nographic`/`-kernel`/`-initrd` combo above runs the kernel in
serial-console-only mode:

```sh
qemu-system-x86_64 -m 512 -vga std -cdrom output/images/novaos.iso
```

You should see GRUB briefly, then **novadesk**'s desktop on screen
(matching `docs/screenshots/novadesk_idle.png`): the NOVA OS wordmark
top-left, a live clock bottom-right, and a dock of eight icons along
the bottom - Terminal, Files, Browser, Settings, Store, Apps, About,
Power Off. QEMU's window captures the mouse on click (press Ctrl+Alt
to release it again); move it onto a dock icon and left-click:

- **Terminal** switches to tty2, which is running `novash` - the same
  `status` / `calc` / `netcheck` shell as before. Press
  Ctrl+Alt+F1 (or however your QEMU/Limbo build sends that) to flip
  back to the desktop on tty1.
- **Files** opens a window - see "The Files window" below.
- **Browser** launches `links -g`, a real web browser, as a
  full-screen takeover rather than a window (needs the network to
  actually be up - add `-net nic -net user` to the QEMU command if
  you didn't already, or use QEMU's default user-mode networking,
  which is on unless disabled). See the note under "Why Browser isn't
  a window" below for why this one app doesn't float like the others.
- **Settings** opens a window with the live network status (device +
  IPv4 address, or "no network"), a **Renew Network** button (re-runs
  DHCP and refreshes the line), and a **Default Wallpapers** button
  that opens the Files window pointed at 6 bundled wallpaper photos -
  pick one and tap **Set as Wallpaper** exactly like any other image.
- **Store** opens a window listing the apps actually in this build -
  see "The Store window" below.
- **Apps** opens a bigger icon+label grid of the same launcher - handy
  if the small dock icons are hard to tap precisely.
- **About** opens a small static info window.
- **Power Off** cleanly shuts the VM down.

Every app above except Browser opens as its own **window**: drag it
by its titlebar to move it, click anywhere on it to bring it to the
front, and click the red **X** in its top-right corner to close it.
Clicking a dock icon for an app that's already open just raises it
rather than opening a second copy. See `docs/screenshots/
novadesk_windows.png` for several windows open and overlapping at
once.

If the screen stays blank instead of showing the desktop, pick the
second GRUB menu entry ("video= fallback") - see the note in
`external/board/novaos/grub.cfg`.

## Running it in Limbo (x86)

Limbo is a QEMU-based PC emulator app (iOS/Android). In Limbo:

1. Copy `novaos.iso` onto the device (file-sharing / iTunes file
   sharing / a cloud drive, depending on platform).
2. Create a new virtual machine in Limbo, architecture `x86_64` (or
   `i386` if you built an i386 defconfig instead - see note below),
   machine type `pc`, at least 512 MB RAM.
3. Set the CD-ROM / ISO image to `novaos.iso` and boot order to
   CD-ROM first. Make sure the emulated video device is a standard
   VGA/VESA-compatible one (Limbo's default "std"/"cirrus" display is
   fine) and that a PS/2 mouse is attached - both are usually the
   default.
4. Boot the VM. GRUB should appear briefly, then the novadesk desktop
   (see `docs/screenshots/`). Tap/click the dock icons as described
   above, drag a window by its titlebar to move it, tap the red X to
   close one; if Limbo's touch input doesn't map to the emulated PS/2
   mouse cleanly, the Terminal is also reachable by sending
   Ctrl+Alt+F2 if Limbo exposes a way to send that key combination to
   the guest.

If your build of Limbo only emulates `i386` (32-bit), rerun the
Buildroot build with `BR2_x86_64` replaced by `BR2_i386=y` (and pick
an i386 CPU variant in menuconfig) - everything else in this tree is
architecture-agnostic.

## What novash can do

```
help              show this help
status            evidence-based status of each subsystem
netcheck [host]   real HTTPS reachability check (default: example.com)
calc <expr>       high-accuracy calculator, e.g. calc 2.5*(3+1/7)
uptime            show system uptime
uname             show kernel/version info
reboot / poweroff
exit              leave novash (drops to a login shell if present)
```

`status` and `netcheck` are the same "never claim a feature works
without proof" behavior the original NOVA_OS NON-NEGOTIABLE spec
called for: they actually run `ping`/`curl` and report the real
exit code, rather than asserting networking "works".

`calc` is a recursive-descent parser over `long double` (80-bit
extended precision, ~18-19 significant decimal digits) supporting
`+ - * / % ^` and parentheses - no arbitrary-precision library
dependency, so it builds anywhere a C compiler does.

## The Files window: running programs and custom wallpapers

Click **Files** on the dock (or Apps grid) to open a window browsing
starting at `/root`. It's a real window - drag its titlebar, close it
with the X, open it again later and it remembers where you were. Each
row shows what it is - folder, image, or runnable program - and:

- **Folders** - click to enter, `..` to go up.
- **Executable files** - click and it runs right there on the
  console, exactly like double-clicking a program in a desktop file
  manager. One honest clarification: this is a Linux-based OS, so
  what it executes are native Linux **ELF** binaries (anything built
  with the executable permission bit set) - not Windows `.exe` files.
  Running real Windows programs would mean including something like
  Wine, which is a large, separate undertaking well beyond a minimal
  Buildroot image; nothing here pretends otherwise.
- **Image files** (`.bmp`, `.png`, `.jpg`/`.jpeg`, `.gif`) - click to
  preview, then **Set as Wallpaper**. BMP is read directly by
  novadesk's own loader; anything else is converted to BMP first by
  shelling out to `/usr/bin/img2wallpaper` (a tiny script wrapping
  netpbm's `anytopnm`/`pnmtobmp`, both included via the defconfig).
  The chosen wallpaper is saved to `/root/.novadesk_wallpaper.bmp` and
  reloaded automatically on the next boot.

**Getting your own downloaded images onto the machine**: since this
is an isolated VM, you need some way to move a file in. The simplest
options, from the novash console (tty2, which already has `curl`):
`curl -O https://example.com/photo.jpg` into `/root/Pictures`, or
attach a second CD-ROM/disk image in QEMU/Limbo containing your
pictures and mount it (`mount /dev/sr1 /mnt`). Either way, once the
file is somewhere under `/root`, the Files window will find it.

## The Settings window

Click **Settings** on the dock (the gear icon) to open its window. It
shows:

- **NETWORK: <iface>: <ip>** (or `no network` if nothing's up yet),
  read straight from the kernel via `getifaddrs()` - no dependency on
  `ip`/`ifconfig` existing in the image.
- **RENEW NETWORK** - runs `dhcpcd -n` to (re)request a DHCP lease,
  then re-reads and redisplays the network line.
- **DEFAULT WALLPAPERS** - opens the same Files window used
  everywhere else, pointed at `/root/Pictures/defaults`, which ships
  with 6 built-in wallpaper photos. Pick one, tap **Set as
  Wallpaper**, and it's saved to `/root/.novadesk_wallpaper.bmp` and
  reloaded automatically on every future boot - identical to setting
  a wallpaper from your own downloaded pictures.

**BACK** or the titlebar's **X** both close the window.

## The Store window

Click **Store** on the dock (the bag icon). It's a visual catalog of
the apps that actually ship in this build, styled like an app-store
grid - **not** a real package manager with anything to download: a
minimal Buildroot image has no package index to fetch from at
runtime, and nothing here pretends otherwise. Terminal, Files,
Browser and Settings are tagged **INSTALLED** (they're really here);
Gallery and Music Player are tagged **COMING SOON** (they aren't -
they're just there to show what a fuller catalog would look like).
Clicking any card reports, truthfully, whether it's really in this
build - the same "never claim a feature works without evidence"
philosophy as novash's `status` command, just in the GUI.

## Why Browser isn't a window

Every other app's content is drawn into its own small off-screen
canvas that novadesk then composites onto the screen - that's what
makes dragging/overlapping/closing possible. `links -g` is a whole
separate program with its own graphics output; getting *that* into a
sub-rectangle of the screen would mean either rewriting a web browser
to render into a buffer instead of the framebuffer directly, or
building a real compositor that can redirect another process's
framebuffer writes (what X11/Wayland actually do, at a totally
different scale than a few hundred lines of `wm.h`). Neither is
realistic for a minimal custom OS, so Browser stays what it was
before: a full-screen takeover that hands the whole display to
`links` and resumes the desktop when it exits.

## Services running on boot

- **SSH** (`dropbear`) - starts automatically. Log in as `root` with
  the password `novaos` (set via `BR2_TARGET_GENERIC_ROOT_PASSWD` in
  the defconfig) from your host: `ssh root@<vm-ip>` (for QEMU's
  default user-mode networking, forward a port first, e.g. add
  `-net user,hostfwd=tcp::2222-:22` to the QEMU command, then
  `ssh -p 2222 root@localhost`). **Change this password** (`passwd`,
  from either `novash` or an SSH session) before exposing the VM to
  any network beyond your own machine - a known default password is
  fine for a local/offline test VM, not for anything reachable by
  other people.
- **Time sync** (`openntpd`) - syncs the clock over NTP on boot if
  the network is up; `novadesk`'s taskbar clock and `novash`'s
  `status`/`uptime` reflect whatever the kernel's clock reads, synced
  or not.
- **Browser** (`links -g`) isn't a background service, but depends on
  the same networking - DNS, DHCP (`dhcpcd`), and the VM actually
  having a route out - as everything else here.

None of these were reachable/testable from this sandbox (no network,
no SSH client to dial into a VM that doesn't exist here) - they're
standard Buildroot packages used in the ordinary way, not custom
code, so the main risk is a renamed config symbol in your Buildroot
version (see the `make menuconfig` fallback above), not broken logic.

## Project layout

```
novaos-linux/
  README.md
  docs/screenshots/             <- novadesk, pre-rendered & verified (see above)
  .github/workflows/build.yml   <- builds novaos.iso on GitHub's free runners
  external/                     <- Buildroot "BR2_EXTERNAL" tree
    external.desc
    external.mk
    Config.in
    configs/novaos_x86_defconfig
    package/novash/
      Config.in
      novash.mk
      src/novash.c
    package/novadesk/
      Config.in
      novadesk.mk
      src/novadesk.c            <- real /dev/fb0 + mouse + VT-switch + exec target
      src/novadesk_test.c       <- offline test harness (renders to .ppm)
      src/image_test.c          <- offline BMP loader/writer verification
      src/wm.h                  <- window manager: drag/raise/close/z-order/compositing
      src/scene.h               <- desktop floor + dock bar, shared by real+test targets
      src/scene_files.h         <- the Files + image-preview window content
      src/scene_settings.h      <- the Settings window content
      src/scene_about.h         <- the About window content
      src/scene_store.h         <- the Store window content
      src/scene_apps.h          <- the Apps launcher grid window content
      src/render.h              <- generic 2D drawing primitives
      src/image.h               <- BMP load/save + nearest-neighbor scaling
      src/filebrowser.h         <- directory listing + file-type classification
      src/net_info.h            <- primary IPv4 address via getifaddrs()
      src/novafont.h            <- built-in 5x7 bitmap font
    board/novaos/
      post-build.sh
      genimage.cfg
      grub.cfg
      kernel.fragment           <- forces fb/DRM/mouse driver support on
      rootfs-overlay/etc/inittab
      rootfs-overlay/etc/issue
      rootfs-overlay/usr/bin/img2wallpaper  <- any image -> BMP, via netpbm
      rootfs-overlay/root/Pictures/         <- drop downloaded images here
      rootfs-overlay/root/Pictures/defaults/  <- 6 bundled default wallpapers
```
