# Milestone 1 – on-site test checklist

**Goal:** prove the hardest part works on a real building computer. The P200's picture
must reach Zoom through **ChapelCast Camera**, and its audio must reach Zoom through **VB-CABLE**.
Presets must recall over NDI.

This build is a **test screen** for you (the STS), not the volunteer screen. That screen arrives in milestone 2.

## Before you go (one time per computer)

1. Install the **NDI Runtime** or **NDI Tools** (free): https://ndi.video/tools/
2. Install **VB-CABLE** (free donationware): https://vb-audio.com/Cable/
   Run its installer as administrator, then **restart Windows**.
3. Download the test build: GitHub → *Actions* → latest **build** run →
   *Artifacts* → `ChapelCast-windows-x64-…`. Unzip it to **`C:\ChapelCast`**.
   Don't run it from Downloads: the camera is registered at whatever folder it's in.
4. In `C:\ChapelCast`, right-click **`install.bat`** → **Run as administrator**.
   (Windows may warn about an unknown publisher: *More info → Run anyway*.)

## At the building (computer on wired Ethernet)

| # | Step | Expected | ✅/❌ + notes |
|---|------|----------|--------------|
| 1 | Open `ChapelCast.exe` | The window opens. The NDI status shows "NDI runtime …". The ChapelCast Camera status shows **Ready**. The microphone shows **Sending to VB-CABLE**. | |
| 2 | Wait up to 10 seconds | The camera list shows the P200 (e.g. `BIRDDOG-XXXX (CAM)`) | |
| 3 | Choose the P200 → **Connect** | The preview shows the chapel with a **red** border and "LIVE · CAMERA". The "Zoom hears" meter moves with chapel sound. | |
| 4 | Open Zoom → Settings → Video → Camera: **ChapelCast Camera** | Zoom shows the same picture, not mirrored. The ChapelCast "Zoom" status says an app is using it. | |
| 5 | Zoom → Settings → Audio → Microphone: **CABLE Output (VB-Audio Virtual Cable)**. Speaker: your normal speakers. | Zoom's mic level moves with chapel audio | |
| 6 | Zoom → Audio → enable **Original sound for musicians**, then in the meeting turn **Original sound: On** | Organ and hymns are not cut out by noise suppression | |
| 7 | Join a test meeting from a phone | The phone sees the chapel and hears it. Note how far the audio is ahead of or behind the video. | |
| 8 | Press **Mute** | The phone goes silent within about a second, and the button turns red. Press again: sound returns smoothly. | |
| 9 | Press presets **30–38** (any you have stored) | The camera moves to each stored position | |
| 10 | Unplug the camera's network cable (or power) for 10 s | Within about 2 s the preview **and Zoom** show **"We'll be right back"** and go **silent**. The border turns amber. | |
| 11 | Plug it back in | The camera returns by itself within a few seconds, with sound | |
| 12 | Leave it running for 60+ minutes | No freezes, no growing audio delay, no crash | |
| 13 | Close ChapelCast while Zoom still uses the camera | Zoom shows a still or black image (expected). Reopening ChapelCast resumes it. | |

## Sacrament crossfade (test video)

Put a video named **`video.mp4`** in `C:\ChapelCast` (next to `ChapelCast.exe`), or use **Choose…**
under *Sacrament video (test)*. The status under it should say **Ready: video.mp4**.

| # | Step | Expected | ✅/❌ + notes |
|---|------|----------|--------------|
| S1 | With the camera live, press **Sacrament** | The picture crossfades to the video over about ¾ s. The border and tag turn **amber**. Chapel audio fades out and the video's audio fades in. | |
| S2 | Listen on the phone in Zoom | You hear **only** the video's audio, with no chapel sound underneath | |
| S3 | Let it run past the end of the video | It loops seamlessly | |
| S4 | Press **Camera** | The picture crossfades back. The video's audio fades out over about 2 s, and chapel audio returns. | |
| S5 | Press **Mute** during the sacrament video | Silence. Press again and the video audio returns. | |
| S5b | During the sacrament, press a preset | The **camera preview** (top right, "NOT on Zoom") shows the camera moving. Zoom keeps showing the sacrament video. | |
| S6 | Try **Crossfade (ms)** at 500 and 1000 | Choose the one that feels right for Sundays | |

## Presets

The preset buttons send **1–9** by default. Change **First button sends** to 31 later for 31–39.
Hovering a button shows the exact NDI preset number it sends. If every button goes to the *next* position
(button 1 goes to where 2 should be), tick **Camera counts from 0**.

## If something fails

- Click **Open log folder** and send the newest `chapelcast-YYYYMMDD.log`, plus a phone photo of the screen.
- **No sound in Zoom but the meter moves:** in Windows Sound settings → *CABLE Input* → Properties →
  Advanced, set the format to **2 channel, 24 bit, 48000 Hz**. Do the same for *CABLE Output* on the Recording tab.
  Then click **Restart audio**.
- **Zoom doesn't list ChapelCast Camera:** re-run `install.bat` as administrator, then fully quit Zoom
  (from the system tray) and reopen it.
- **Camera not listed:** check that NDI Studio Monitor sees it on the same computer. If it doesn't, it's a network or firewall issue
  (allow NDI through Windows Firewall).

## Also check while you're there

- [ ] P200 firmware version: ________ (Is NDI|HX available? It isn't needed on wired Ethernet.)
- [ ] Presets 30–38 set from the BirdDog web page **are** recalled by ChapelCast over NDI. Yes / No
- [ ] Clear Touch RL 500 (if available): is it listed, does the picture come through, and do presets recall?
