# Chirp

Chirp is a Windows soundboard for friends. Pick a sound, add a GIF or a message, and send it to whoever’s online. Your friends can react right from the notification.

AI originally built Chirp for me and my friends. We wanted to turn our inside jokes into sounds we could send each other while gaming. I’m sharing it so your group can build its own collection.

## What you can do

- **Make a soundboard.** Pick the part you want on a waveform, trim it to ten seconds or less, set its volume and add an optional picture. All of it happens on your PC.
- **Organize it.** Favorites, sound packs, saved combos (a sound, GIF and message together), search, a length filter, grid or list view in three sizes, and **Mini Chirp**, a small always-on-top window of your favorites.
- **Send a ping.** Choose who hears it and attach a GIF from a shared folder or upload your own.
- **React without leaving your game.** Reply with LOL or Love from an animated notification while Chirp runs in the tray.
- **Control what you hear.** Adjust each friend’s volume or mute them. Fullscreen games hide popups while sounds still play. **Do not disturb** turns off every Chirp notification: no ping sounds, popups, reactions or tray notices.
- **Look back.** **Ping history** keeps the last 50 pings you received on this PC, ready to replay. You can turn it off or clear it.
- **Hear what you send.** Sending a ping plays the sound for you too.
- **Set your status.** Choose Online, Away, Busy or Invisible from the button beside your name. Invisible shows you as offline to your Circle.
- **See who shared each sound.** List view and each sound’s ··· menu show who shared it, and search finds sounds by sharer. New sounds carry a NEW badge until you play them. The member who shared a sound can rename it.
- **Make it yours.** Five terminal themes, **Master Prompter**, **Root**, **Cipher**, **Daemon** and **Kernel**, each with its own feel (font, shapes, buttons, title style and background texture), colors and icon, in light or dark. Chirp's window, tray and shortcut icons follow your theme. Add an optional tint (Lagoon, Midnight, Forest, Ember, Orchid or Glacier), pick an accent color and choose a notification style. Everything is drawn by the app itself with no extra downloads.

## Get started

Everyone uses the same Windows x64 installer, **Chirp-Setup-v0.2.3.exe**. This beta still displays **Chirp Circle** in the installer and window title.

**Chirp Circle** is the hosting service built into Chirp. One friend hosts the shared library and everyone else joins with an invite. There’s no separate server to install.

1. **Join or host.** Choose a display name. If you have an invite, paste it and select **Join and sync**. To start a group, follow the hosting steps below.
2. **Pick a sound.** Chirp opens on **Favorites**. Switch to **All sounds** and click a sound to hear it. Hover over it and use **···** to add it to Favorites or a pack.
3. **Send it.** Choose who hears your pings with the switches under **Online now** or in **My Circle**. Add an optional message or GIF, hover over a sound and press **Send**. Press **Ctrl+Alt+S** to stop playback when the shortcut is available.

## Host a group with Chirp Circle

Select **Create a Circle**, choose a dedicated folder and press **Start hosting**. Review the host address under **My Circle**, then use **Copy invite** and share it privately. Keep Chirp open or in the tray while hosting.

The host watches Sounds and GIFs inside the chosen folder. Add WAV, MP3 or Ogg Vorbis files directly to Sounds. Use **Add sound** to trim longer recordings on your PC before sharing up to ten seconds. Direct folder imports use the first ten seconds.

Place GIFs in named folders under GIFs. Custom uploads go to GIFs/Uploaded. Sounds sync automatically and GIFs download as needed. The beta supports up to 250 shared sounds, 1,500 GIFs and 32 members plus the host. GIFs have an 8 MB limit and decoding limits.

The host keeps who shared each sound, a private rename code for each upload and any sound pictures beside its own settings, not in the shared folder. Files copied straight into Sounds have no uploader name. The host can disable member uploads, replace an invite or remove a member. Replacing an invite preserves current memberships. Removing someone also replaces the invite. Downloaded copies remain on members’ devices.

## Connections and privacy

Settings → **Privacy & network** explains all of this in plain language inside the app.

Start on the same local network. The host listens on TCP and UDP port 49317. Remote friends need a reachable IPv4 address or hostname and may require network configuration. Direct UDP pings may fail on restrictive networks. There is no central relay.

Anyone with a current invite can join. Use this beta with trusted friends. The app exchanges display names, public identifiers and network addresses for direct communication. Each installation generates its own identity. Uninstalling closes Chirp, including from the system tray. Profiles, invites and cached media stay in the local user’s application data after uninstall. Keep that data private. Only share media you have permission to distribute.

## Beta status

Version 0.2.3 gives every theme its own feel and a matching app icon. Like 0.2.1, it was tested with isolated Wine profiles on one Linux computer (0.2.0 was also tested on a Windows 11 virtual machine). Separate internet connections still need testing. Members on 0.1.0 through 0.2.2 can stay in a 0.2.3 Circle. 0.1.0 members don't see statuses, uploader names or sound pictures, and an Invisible member looks online to them. A 0.2.1 or newer member in a 0.1.0 Circle shares sounds without pictures. **Settings → Sync & Privacy → Check for updates** looks for the newest release on this GitHub repository, checks the installer against the release's SHA256SUMS and asks before installing. See [BUILD.md](BUILD.md) for build and test details.
