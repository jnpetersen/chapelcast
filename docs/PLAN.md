# ChapelCast plan

ChapelCast is a free, open-source, **standalone Windows app** for volunteers who run sacrament-meeting Zoom
broadcasts. It feeds the chapel camera (NDI, USB, built-in or a capture card) into Zoom and switches to a sacrament screen at the press of one button.

*ChapelCast is not an official product of The Church of Jesus Christ of Latter-day Saints.*

**Standalone means:** no accounts, no server, no website and no check-ins. Every setting, picture and video is on the
computer, in `Documents\ChapelCast`. The internet is used only for "Install for me" in Setup, and to ask GitHub for new versions (can be switched off).
(An earlier plan had an online service for stakes. It was dropped in December 2026.)

## 1. What it does

| Now | Later, if wanted |
|---|---|
| One camera at a time: NDI (BirdDog P200, Clear Touch RL 500), USB, built-in, or HDMI through a capture card | Split screen, two cameras |
| "ChapelCast Camera" webcam and sound for Zoom | NDI output to a BirdDog Play and stand monitors |
| Sacrament screen: any pictures (slideshow) or a video, plus a screen builder | Overlays, ProPresenter-style cues |
| Camera preset buttons | macOS |
| "We'll be right back" when the camera drops | Auto-update, signed installer |
| Setup window that installs what's missing | |

**Target:** Windows 10 22H2 or newer, x64, on wired Ethernet.

## 2. Windows in the app

- **Main screen:** what Zoom sees, Camera / Sacrament / Mute, the sound meter, preset buttons (names only), and a
  camera check while the camera is off air. Problems show as a banner over the top bar and never move the controls.
- **Sacrament screen:** a gallery of everything in the library. Click one picture or video, or several pictures for a
  slideshow in the order clicked. "Add pictures or a video" and drag-and-drop copy files in. Files dropped into the
  `Media` folder appear by themselves.
- **Make a screen:** photo or plain color, up to 8 pieces of text, any installed font, size, color, alignment, drop
  shadow (softness, distance, strength, color), outline, band, darken, zoom and position, undo. The result is saved
  as a 1920×1080 PNG and can be edited again.
- **Settings:** ward and building names, camera, presets, wording, timing.
- **Setup:** installs or links to the NDI Runtime and VB-CABLE, repairs ChapelCast Camera, and lists the Zoom steps.
- **Status:** what works and what doesn't, and the logs.

## 3. Switching and sound rules

| On air | What Zoom hears |
|---|---|
| Camera | The chapel sound in the NDI stream |
| Sacrament | The video's own sound, or silence for pictures. Camera sound is fully cut. |
| "We'll be right back" | Silence |
| Mute | Silence |

- **Camera sound is never a fallback.** If the sacrament video fails, the result is silence and a plain screen.
- Picture and sound fade together (default 750 ms). Sacrament sound fades out over 2 s.
- If VB-CABLE is missing there is no sound output at all. ChapelCast never plays through the laptop's speakers,
  because in the chapel that would echo.
- A USB, built-in or capture-card camera follows the same rules, with its sound from a microphone or sound input the
  user picks. If the camera and the sound input clearly belong together, ChapelCast picks it. It never picks the
  laptop's own microphone by itself, because that could broadcast a private conversation.
- **Listen on this computer** plays the chapel sound locally for someone in another room. It is off at every start, asks
  for confirmation once per session, ignores Mute and what is on air, and never plays into VB-CABLE.
- Output is 1920×1080 at 30 fps.

## 4. Software ChapelCast can't include

| Software | Why it's separate | What ChapelCast does |
|---|---|---|
| **NDI Runtime** (Vizrt) | It has its own license, which the user accepts in its installer | Downloads it from `downloads.ndi.tv`, checks that Windows trusts the signature and that the publisher is Vizrt/NDI, then opens the installer. Or opens the download page. |
| **VB-CABLE** (VB-Audio) | It's a Windows driver. VB-Audio allows other apps to install it if VB-CABLE is credited and users can see that it is donationware | Downloads the driver pack from `download.vb-audio.com`, checks its SHA-256 and publisher, then installs it. Or opens the download page. |

Updating VB-CABLE: the address and SHA-256 are pinned together in `app/src/Prereqs.cpp`.

### Can we replace VB-CABLE with our own virtual microphone?

**Not realistically.** ChapelCast Camera works without a driver because Zoom loads webcam plug-ins (DirectShow) in
ordinary user mode. Windows has no equivalent for microphones: programs only see sound devices that come from a
**kernel driver**. Windows only loads such a driver if Microsoft has signed it, which requires:

- an organization registered in Microsoft's Hardware Developer Program;
- an **EV code-signing certificate**, bought and renewed yearly;
- ongoing driver maintenance, where a bug can crash the whole computer.

The open-source alternative (VirtualDrivers/Virtual-Audio-Driver) was checked in December 2026. Its README still asks
for Windows test mode, and its open issues include signature rejections and a silent microphone.

VB-CABLE is already signed and widely used, so ChapelCast installs it instead. If the project ever has an
organization and a budget, Microsoft's SysVAD sample (MIT/MS-PL) is the starting point.

## 5. How it's built

| Area | Choice |
|---|---|
| App | C++20, Qt 6 (QML). The program is composited on the CPU: two sources and a crossfade. |
| NDI | NDI SDK headers, runtime loaded while running. Presets through `recv_ptz_recall_preset` (0–99). |
| Local cameras | Qt Multimedia (Windows Media Foundation). Picks the mode closest to 1080p that runs at 24 fps or more. No preset control. |
| Webcam | Our DirectShow filter, based on softcam (MIT), 64- and 32-bit |
| Sound | Our mixer into VB-CABLE's "CABLE Input". Zoom uses "CABLE Output". |
| Settings | `chapelcast-config.json` (version 2). Version 0.2 files are upgraded automatically. |
| Installer | Inno Setup, built by GitHub Actions on every push and attached to releases for `v*` tags |

CI also runs the installer on a clean Windows machine and has ChapelCast install the NDI Runtime there.

## 6. Open items

- Confirm at the building that presets land on the right numbers (or need "counts from 0").
- Apply to the SignPath Foundation, so Windows stops warning about the ChapelCast installer.
- Hymns stay on hold unless the Church's IP Office gives permission (`ip-office-permission-request.md`). The app makes
  no requests to churchofjesuschrist.org.
