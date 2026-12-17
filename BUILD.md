# Building Chirp 0.2.3 Beta

The build produces a per-user Windows x64 installer with the client, hosting service, generated icon, six original synthesized sounds and third-party notices. No membership or host configuration is required to build it.

## Toolchain

Use a Linux build environment with Bash, GNU make, tar, curl, coreutils, Python 3, Pillow, NSIS and the MinGW-w64 x86_64 POSIX C and C++ compilers. The build uses C++17, size optimization, static linking, section garbage collection and solid LZMA compression.

Run from the source root.

```sh
bash dependencies.sh
bash build.sh
(cd Builds && sha256sum -c SHA256SUMS)
```

The first script downloads libsodium 1.0.21, miniaudio 0.11.23 and stb_vorbis. It verifies SHA-256 hashes before building. If upstream changes the stb file, the checksum check stops the build. Review changes before updating hashes. The second script generates the artwork and audio, compiles the executable, then runs NSIS. Build timestamps can change the binary hashes.

Third-party notices are in Application/LICENSES.txt and the installed application directory. The application has no publisher signing certificate. Check for updates reads the newest release of derpygiants734-droid/chirp-public through the GitHub API. Each release must use the tag vX.Y.Z and include Chirp-Setup-vX.Y.Z.exe and a SHA256SUMS file that lists it. The app downloads the installer only from that release and verifies the SHA-256 before offering to run it.

## Testing

Use disposable Windows profiles on a private test network. Never reuse a real invite, profile or media folder. Start with a clean installation and check that both entry fields are empty. Host a test folder in one profile and paste the invite into the other. Verify that adding or removing a supported sound in the shared folder updates the sound list and that a named GIF folder appears in the library. Test direct pings, reboot both clients, rotate the invite, toggle uploads, remove a member and uninstall. Uninstall (and installing over a running copy) must quit Chirp, including when it is hidden in the tray: the installer sends WM_APP+9, which 0.2.2 and later handle, then falls back to taskkill for older builds. The installer posts the message and waits up to 10 s for Chirp to exit. Themes: Application/ui.h feels[] sets each theme's font, shape, texture, title style and tag. Application/appicon.h writes the active theme's icon to %LOCALAPPDATA%\ChirpCircle\theme-icon-<n>.ico and points Chirp's own shortcuts at it. When testing under Wine, use a prefix whose Desktop is not linked to the real home folder, with winemenubuilder disabled. Disconnecting a member cannot erase copies already downloaded.

Tests/drive.cpp is a UI automation helper for isolated Windows test sessions. Compile it with the same C++ compiler using -static. Tests/media.cpp is a separate console integration helper. Use the application link command in build.sh from Application, replacing main.cpp and board.res with ../Tests/media.cpp and omitting -municode and -mwindows. Give it a separate output filename. It takes a temporary invite file, a mode (expired, locked or write) and a fixture directory containing 12-second tone.wav, tone.mp3, tone.ogg and a small demo.gif. The write test publishes generated fixtures to the test Circle. It also checks the on-PC waveform and range preview, publishing with a picture, the uploader credit and NEW lines, the picture route, and that only the uploader's rename code can rename a sound. Keep all test artifacts outside the public package.
