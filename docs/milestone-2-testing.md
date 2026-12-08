# Milestone 2 – testing the volunteer screen

This build replaces the milestone 1 test screen with the **volunteer screen**. Technical settings moved to the
**Status** window.

## Installing

1. Run **ChapelCast-Setup-x.y.z.exe** (from the GitHub release). Windows may say "Windows protected your PC"
   because the installer isn't signed yet: click **More info → Run anyway**. It needs an administrator password.
   - It installs to Program Files, adds Start menu and desktop icons, registers **ChapelCast Camera** and installs
     the Microsoft C++ runtime.
   - If an older test build was registered with `install.bat`, run that folder's `uninstall.bat` as administrator
     first, then delete the folder. Otherwise Zoom may list two cameras.
2. If the last page lists **NDI Tools** or **VB-CABLE**, install them (restart after VB-CABLE).
3. In Zoom: camera **ChapelCast Camera**, microphone **CABLE Output**, and turn on **Original sound for musicians**.
4. Start ChapelCast once, then set it up as below. Settings live in *that Windows user's* Documents folder, so do
   this while signed in as the account the volunteer will use.

Updating: run the newer setup over the old one. Close Zoom first (or let the installer close it). Settings and
media are kept. Uninstall from Settings → Apps.

## What's new

- The volunteer screen shows what Zoom sees, the **Camera / Sacrament / Mute** buttons, the meter, presets by name
  (no numbers), and a **camera check** while the camera is off air.
- Warnings appear as a banner over the top bar, so nothing on the screen moves.
- **Sacrament screen:** a slideshow of the stake's pictures (20 s each, 2 s crossfade, "Sacrament in Progress" band
  on pictures without their own words) **or** one looped video. The ward picks which in **Sacrament screen…**.
- **Status** (top right, or click the status bar or a banner) holds the NDI camera choice, the health list,
  "Camera counts from 0", the crossfade length and buttons to open the settings file, media folder and logs.

## Setting up (until the stake website exists)

Run ChapelCast once. It creates:

```
Documents\ChapelCast\chapelcast-config.json   ← settings (edit with Notepad)
Documents\ChapelCast\Media\                   ← pictures and videos go here
```

Edit the settings file (**Status → Open settings file**). The app reloads it as soon as you save; there's no need
to restart.

- **ward** – `name` and `building` appear in the top bar.
- **camera.presets** – up to 9 `{ "label": "Pulpit", "number": 1 }`. This is where you change the presets to
  31–39 later: just change the numbers. (The milestone 1 "first button" setting is no longer used.)
- **camera.ndiName** – filled in automatically when you pick the camera in Status.
- **library.images** – the stake's pictures: `{ "id": "img1", "file": "sacrament1.jpg", "hasText": false }`.
  Use `"hasText": true` when the picture already has words on it, so no band is added.
- **library.videos** – `{ "id": "vid1", "title": "…", "file": "sacrament.mp4", "size": 0 }`. If `size` is the
  file's exact size in bytes, a different file with the same name is refused. `0` skips the check.
- **stake** – `sacramentText`, `standbyText`, `slideSeconds`, `slideFadeSeconds`, `transitionMs`.
- **wardChoice** – written by the Sacrament screen panel. You don't need to edit it.

Copy the pictures and the video into `Media\`. Your old `C:\ChapelCast\video.mp4` is not used any more: copy it
to `Media\sacrament.mp4`.

## Checklist

| # | Do | Expect |
|---|---|---|
| 1 | Start ChapelCast with the camera on the network | The ward and building appear in the top bar. The camera connects by itself after you have picked it once in Status. |
| 2 | Look at the screen | No numbers on the preset buttons. The status bar shows Camera, Zoom and Microphone dots plus the sacrament summary. |
| 3 | Press each preset | The camera moves. If every shot is one off, tick **Camera counts from 0** in Status. |
| 4 | Open **Sacrament screen…**, choose **Pictures**, tick two or three, reorder them, then **Save** | The status bar reads "Sacrament screen: N images". |
| 5 | Press **Sacrament** | Crossfade to the first picture with the "Sacrament in Progress" band (not on pictures marked `hasText`). The camera check appears on the right. Camera sound is gone. |
| 6 | Wait 40 s | The pictures change every 20 s with a 2 s crossfade, then loop. |
| 7 | During the sacrament, press a preset | The camera check shows the move. Zoom doesn't. |
| 8 | Press **Camera** | Crossfade back. The camera check disappears. |
| 9 | Sacrament screen panel: choose **A video**, then **Save**, then press **Sacrament** | The video plays from the start with its sound, and loops. |
| 10 | Rename the video in `Media\` and wait a moment | An amber banner says the video is missing. The status bar reads "… images (instead of the video)". Rename it back and the banner clears. |
| 11 | Put a picture in the library that isn't in `Media\` | The panel marks it "missing", and it is skipped in the slideshow. |
| 12 | Break the settings file (delete a `}`) and save | An amber banner names the problem, and the app keeps its last settings. Fix it and save. |
| 13 | Unplug the camera's network cable while on Camera | A red banner and "We'll be right back" appear within about 2 s. Plug it in and the camera comes back by itself. |
| 14 | Press **Mute** | The button turns red and reads "Muted – tap to unmute". The meter label reads "Zoom hears nothing (muted)". |

## Known limits of this build

- The settings are local only. The stake website (milestone 3) and the sync (milestone 4) replace hand editing.
- Sharing the media folder through Google Drive or OneDrive works, because the app notices new files. Point the
  sync at `Documents\ChapelCast\Media`.
