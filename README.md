# Chirp

Chirp is a Windows soundboard for friends. Pick a sound, add a GIF or a message, and send it to whoever’s online. Your friends can react right from the notification.

AI originally built Chirp for me and my friends. We wanted to turn our inside jokes into sounds we could send each other while gaming. I’m sharing it so your group can build its own collection.

## What you can do

- **Make a soundboard.** Trim recordings to ten seconds or less, preview clips locally and pin your favorites.
- **Send a ping.** Choose who hears it and attach a GIF from a shared folder or upload your own.
- **React without leaving your game.** Reply with LOL or Love from an animated notification while Chirp runs in the tray.
- **Control what you hear.** Adjust each friend’s volume, mute individual friends or enable fullscreen Do Not Disturb. **Do not disturb** turns off every Chirp notification: no ping sounds, popups, reactions or tray notices.
- **Hear what you send.** Sending a ping plays the sound for you too.
- **Set your status.** Choose Online, Away, Busy or Invisible from the button beside your name. Invisible shows you as offline to your Circle.
- **See who shared each sound.** Sounds shared through the app show the member who added them.
- **Make it yours.** Choose light or dark mode, four accent colors, a notification style and the **Master Prompter** theme, a console-style redesign drawn by the app itself with no extra downloads.

## Get started

Everyone uses the same Windows x64 installer, **Chirp-Setup-v0.2.0.exe**. This beta still displays **Chirp Circle** in the installer and window title.

**Chirp Circle** is the hosting service built into Chirp. One friend hosts the shared library and everyone else joins with an invite. There’s no separate server to install.

1. **Join or host.** Choose a display name. If you have an invite, paste it and select **Join and sync**. To start a group, follow the hosting steps below.
2. **Pick a sound.** Chirp opens on **Favorites**. Switch to **All sounds**, press **Play** to preview a clip, or hover over it and click **Pin**.
3. **Send it.** Choose recipients in **My Circle**, return to the sound library, add an optional message or GIF and press **Send**. Press **Ctrl+Alt+S** to stop playback when the shortcut is available.

## Host a group with Chirp Circle

Select **Create a Circle**, choose a dedicated folder and press **Start hosting**. Review the host address under **My Circle**, then use **Copy invite** and share it privately. Keep Chirp open or in the tray while hosting.

The host watches Sounds and GIFs inside the chosen folder. Add WAV, MP3 or Ogg Vorbis files directly to Sounds. Use **Add sound** to trim longer recordings locally before sharing up to ten seconds. Direct folder imports use the first ten seconds.

Place GIFs in named folders under GIFs. Custom uploads go to GIFs/Uploaded. Sounds sync automatically and GIFs download as needed. The beta supports up to 250 shared sounds, 1,500 GIFs and 32 members plus the host. GIFs have an 8 MB limit and decoding limits.

The host keeps a small list of who shared each sound beside its own settings, not in the shared folder. Files copied straight into Sounds have no uploader name. The host can disable member uploads, replace an invite or remove a member. Replacing an invite preserves current memberships. Removing someone also replaces the invite. Downloaded copies remain on members’ devices.

## Connections and privacy

Settings → **Privacy & network** explains all of this in plain language inside the app.

Start on the same local network. The host listens on TCP and UDP port 49317. Remote friends need a reachable IPv4 address or hostname and may require network configuration. Direct UDP pings may fail on restrictive networks. There is no central relay.

Anyone with a current invite can join. Use this beta with trusted friends. The app exchanges display names, public identifiers and network addresses for direct communication. Each installation generates its own identity. Profiles, invites and cached media stay in the local user’s application data after uninstall. Keep that data private. Only share media you have permission to distribute.

## Beta status

Version 0.2.0 was tested with isolated Wine profiles and a Windows 11 virtual machine on one Linux computer. Separate internet connections still need testing. Members on 0.1.0 can stay in a 0.2.0 Circle; they don't see statuses or uploader names, and an Invisible member looks online to them. Updates are manual until a release source is configured. See [BUILD.md](BUILD.md) for build and test details.
