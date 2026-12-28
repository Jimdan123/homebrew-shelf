Homebrew Shelf — Archive.org browser patch
============================================

This ZIP overlays five files in the repository:

  include/archive.h
  include/ui.h
  source/archive.c
  source/main.c
  source/ui.c

What it adds
------------
- Press SELECT in Homebrew Shelf to switch between Universal-DB and Archive.org.
- Archive.org uses the preset item ID: GBA-CIA-3DS.
- The app downloads Archive.org metadata and automatically lists its .cia files.
- D-pad navigation, L/R page movement, X search, A install, B cancel.
- The selected CIA is streamed directly from HTTPS into the existing 3DS installer.
- No QR code, manual item ID entry, filename typing, PC-side server, or SD-card removal.

Install the patch
-----------------
1. Make a backup or commit your current repository.
2. Extract this ZIP at the root of your homebrew-shelf repository.
3. Allow it to overwrite the five files listed above, keeping their folder paths.
4. Commit and push the changes to GitHub.
5. Open the repository's Actions tab and run/check the Build workflow.
6. Download the generated homebrew-shelf.3dsx (and/or CIA) artifact and test it on your 3DS.

Controls
--------
- SELECT: switch source (Universal-DB / Archive.org)
- D-pad: move selection
- L / R: move one page
- X: search
- A: confirm/install
- B: cancel current download or leave confirmation
- START: exit

Important
---------
This patch is written against the repository layout and APIs inspected for
Jimdan123/homebrew-shelf on 2026-12-28. It has not been compiled with devkitARM
in this environment. Check the GitHub Actions build before installing it.
Only install CIA files you are legally entitled to use. The existing installer
rejects CIA content that is not a normal application.
