# Homebrew Shelf

A Nintendo 3DS app that lists free homebrew from [Universal-DB](https://db.universal-team.net)
and installs it over Wi-Fi. It needs a 3DS with custom firmware (Luma3DS).

## Build on GitHub (nothing to install)

1. Put these files in a new GitHub repository, including the hidden `.github` folder.
2. Open the **Actions** tab and wait for **Build** to finish.
3. Download `homebrew-shelf` from the run's page and unzip it.

## Build on your computer

1. Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the 3DS tools.
2. Install the libraries: `(dkp-)pacman -S 3ds-dev 3ds-curl 3ds-mbedtls 3ds-zlib 3ds-jansson citro2d`
3. Run `make` in this folder.

## Install with a QR code

In FBI on the 3DS, choose **Remote Install**, then **Scan QR Code**, and scan `qr.png`.
It always installs the newest release.

To publish a new version, create a release on GitHub with a new tag such as `v1.0.1`.
The build adds the files to it after a few minutes.

## Run the 3DSX

Copy `homebrew-shelf.3dsx` to the `3ds` folder on the SD card, then open it from the
Homebrew Launcher.

| Control | Action |
| --- | --- |
| D-Pad | Move |
| L / R | Page |
| A | Install (asks first) |
| B | Back, or cancel a download |
| X | Search |
| Y | Next category (opens on games) |
| Touch | Tap the search bar, the Install button or the category name |
| START | Exit |

If the app says it can't verify the server, check the date and time on the 3DS.

## Code

- `source/main.c`: start-up, buttons and touch
- `source/ui.c`: the screens
- `source/draw.c`: drawing with the 3DS GPU
- `source/catalog.c`: reads the homebrew list
- `source/net.c`: HTTPS downloads
- `source/install.c`: streams a CIA into the system installer

`romfs/cacert.pem` is Mozilla's certificate list, from the certifi package (MPL 2.0).
