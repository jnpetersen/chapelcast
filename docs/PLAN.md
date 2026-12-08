# ChapelCast – v1 Plan (Ward edition)

ChapelCast is a free, open-source Windows app for wards of The Church of Jesus Christ
of Latter-day Saints. Volunteers use it to run sacrament-meeting Zoom broadcasts.
It feeds an NDI chapel camera into Zoom and switches to a sacrament screen with
images or a ward video at the press of one button. A companion web service lets Stake Technology
Specialists (STSs) manage the settings for every ward in their stake.

*ChapelCast is not an official product of the Church.*

---

## 1. Scope

| In v1 (Ward edition) | Deferred to v2 (Stake edition) and later |
|---|---|
| NDI camera source (BirdDog P200, Clear Touch RL 500) | HDMI capture, split screen and picture-in-picture |
| Sacrament screen: STS image slideshow (silent) or a local ward/stake video | Other media such as MP4s and musical-number videos |
| Automatic "We'll be right back" screen when the camera drops | Overlays, multiple outputs, ProPresenter-style cues |
| Camera presets 30–38 recalled over NDI | NDI outputs to a BirdDog Play and stand monitors |
| Virtual webcam and virtual microphone (through VB-CABLE) for Zoom | Several cameras at once (stake conference) |
| STS web service: settings sync, check-ins, dashboard | macOS version, Windows 11 Media Foundation camera |
| Installer with first-run wizard and auto-update | Email alerts, a signed audio driver of our own |

**Target:** Windows 10 22H2 or newer, x64. The computer is connected to the building by Ethernet (required).

## 2. Users and roles

- **Volunteer (ward operator):** never signs in. On first run they enter the **stake code**,
  choose their **ward**, and give their **name** and an optional **phone number**. They see only the Ward operator screen.
  They choose the ward's sacrament background from the STS's approved list.
- **STS:** signs in to the web admin site with **email, password, and an emailed code** whenever
  they sign in on a new device. Manages buildings, chapels, cameras, presets, wards, backgrounds,
  the sacrament image and video library and the dashboard. The STS can invite other STSs or assistants to the stake.
  Setting presets (moving the camera and saving 30–38) requires STS sign-in.
- **Site owner (you):** approves new stakes after manually checking the
  **Stake Unit ID** that the person enters when signing up.

The Ward and Stake features come from a single codebase. **The role assigned on the server decides** which features
are available. The app has no hidden passwords.

## 3. Ward operator screen

See the mockup: https://claude.ai/artifact/RxRh5PD7d4L1NRfBTT31Cj

- A large "What Zoom sees" preview with a red LIVE frame. The frame turns amber during the sacrament.
- **Camera preview while off air:** during the sacrament (or the stand-by screen), a smaller live view of
  the chapel camera, clearly labelled *not on Zoom*, so the volunteer can recall a preset and check the
  shot before pressing Camera. It shows black, never a frozen frame, if the camera has stopped.
- Big **Camera**, **Sacrament** and **Mute** buttons, with labels only and no subtitles. There are no confirmation prompts.
- **Preset buttons** show only the STS's labels. The preset numbers are hidden.
- An audio meter shows what Zoom is hearing.
- Warning banners (sacrament on, camera disconnected) **cover the top bar**.
  They never shift the controls.
- A status bar shows the camera, VB-CABLE, the Zoom camera name and when settings were last updated.

## 4. Switching and audio rules

| Live source | What Zoom hears |
|---|---|
| Camera | Chapel audio carried in the NDI stream |
| Sacrament | The video's own audio, or silence for images. Camera audio is fully cut. |
| "We'll be right back" | Silence |
| Mute (any source) | Silence |

- Video and audio fade together over **0.5–1 s** (the STS can adjust this). Sacrament audio fades out over about 2 s when switching back to Camera.
- **Camera audio is never a fallback.** If sacrament media fails, the result is silence.
- The camera stays connected in the background during the sacrament, so switching back is instant.
- If the camera drops, the app shows "We'll be right back" (the STS's image with configurable text) and keeps reconnecting.
  It returns to the camera automatically when the camera comes back, unless the sacrament screen is active.
- **Output:** 1920×1080 at 30 fps. The virtual camera offers 1080p and 720p.

## 5. Sacrament screen

**The STS provides a library. The ward chooses what it shows.**

- **STS library** (per stake, in the admin website):
  - **Images**: uploaded and resized to 1920×1080 JPEG by the server (typically 200–500 KB each).
    Each image has an **"This image already has text"** checkbox.
  - **Videos**: ward- or stake-made MP4s, with or without audio. **In v1, videos are not uploaded or
    downloaded.** The STS adds a library entry with a **file name** (e.g. `sacrament.mp4`) and the **file size**,
    and shares the file itself through Google Drive or OneDrive. Volunteers place it in
    `Documents\ChapelCast\Media`. Target size **30–50 MB at most**. (A mostly still video with music fits
    10 minutes in about 10–20 MB.)
- **Ward choice** (in the volunteer app, in a small "Sacrament screen" panel, saved on the server for the whole ward so
  every laptop in that ward matches; no sign-in, but only STS-provided items can be chosen):
  - **one video**, which loops until Camera is pressed; or
  - **a set of images, in the ward's chosen order**, shown in turn with a crossfade, looping. The default is all
    of the stake's images. The STS sets the time per image (default 20 s) and the crossfade length (default 2 s).
- **Text:** for images *without* their own text, ChapelCast adds a lower-third band (white text on a soft dark
  band) with the stake's wording, default **"Sacrament in Progress"**. Images marked as having text, and
  videos, get no added text.
- **Audio during the sacrament:**
  - a video plays its own audio (or silence if it has none);
  - images are **silent**;
  - camera audio is **never** heard (the core rule).
- **Video check:** the app checks that the local file matches the STS's recorded size. If the file is missing or doesn't match, it shows a
  warning ("This video isn't the one your STS assigned") and uses the ward's images instead, or a plain
  "Sacrament in Progress" screen if it has none.
- **Downloads** (images and settings): they happen in the background as soon as ChapelCast opens. Media is kept on the laptop and
  downloaded again only when the STS changes something. The status line shows "Sacrament media ready ✓" or
  "Downloading 2 of 3…". If media is not ready, the app uses the last saved copy, or the plain screen.
- **Later:** video uploads (≤50 MB, normalized on the server, with an "I confirm we have the right to
  broadcast this audio" checkbox and a fingerprint check instead of the size check).
- **Hymns (on hold):** image + hymn playlist only if the Church's IP Office grants permission (see
  `ip-office-permission-request.md`). Until then, the app makes **no automated requests to churchofjesuschrist.org**.

## 6. Buildings, chapels and cameras

```
Stake ─┬─ Building ─┬─ Chapel A ── Camera (NDI source name, presets 30–38 with labels)
       │            └─ Chapel B ── Camera
       └─ Ward ── home chapel, chosen sacrament screen (one video, or an ordered set of images)
```

- A Ward app uses **only its home chapel's camera**.
- Stake buildings may have 2 cameras. Assigning several cameras for stake conference is a v2 (Stake edition) feature.
- Presets are recalled with the NDI SDK (`NDIlib_recv_ptz_recall_preset`, preset numbers 0–99).
  v1 has no camera-specific HTTP or VISCA control.
- Real security for camera control depends on the network (for example, a camera VLAN). NDI itself has no authentication.

## 7. Windows app architecture

| Area | Choice |
|---|---|
| Language and interface | C++20, **Qt 6** (Qt Quick/QML) for the screens. In v1 the 1080p30 program is composited on the CPU (two sources and a crossfade). A GPU (QML-scene) compositor waits for the Stake edition's overlays and multiple outputs. |
| NDI | NDI SDK, loaded at runtime from the user-installed **NDI Runtime**, which we do not redistribute |
| Media decoding | Qt Multimedia (FFmpeg backend in Qt 6.8, LGPL) for videos. Qt's image readers for pictures. |
| Virtual camera | Our own **DirectShow source filter**, based on softcam (MIT), named "ChapelCast Camera", x64 and x86 |
| Virtual microphone | Audio output through WASAPI to **VB-CABLE** ("CABLE Input"). Zoom uses "CABLE Output". |
| Audio engine | Our own small mixer with per-source gain and fades, plus a delay setting to keep audio in sync with video |
| Settings and cache | Local JSON settings plus cached media. The app runs on its last saved settings when offline. |
| Installer and updates | Inno Setup. Auto-updates come from GitHub Releases and install only at startup, never while live. |
| Code signing | Apply to the SignPath Foundation (free for open source). Until then the Windows "unknown publisher" warning appears. |

**First-run wizard:**
1. Check that the NDI Runtime is installed.
2. Check that VB-CABLE is installed, with a download link and a "Check again" button. Setup cannot continue until it is installed.
3. Enter the stake code, choose the ward, and enter a name and optional phone number.
4. Follow an illustrated Zoom guide: choose "ChapelCast Camera" and "CABLE Output", and turn on **Original sound for musicians**.

## 8. Web service

| Area | Choice |
|---|---|
| Hosting | Your DigitalOcean server (Ubuntu with Docker). **haproxy** routes `chapelcast.comp-nerds.com` → `127.0.0.1:<port>` and handles HTTPS. |
| Stack | Docker Compose running the **Node/TypeScript** API (Hono or Fastify) and the **PostgreSQL** database used only by this app |
| Admin website | A small web app served by the same service |
| Email | Resend (free plan) for STS sign-in codes and invitations |
| Storage | Uploaded sacrament images on server storage, with nightly backups (no video uploads in v1) |
| Deploy | GitHub Actions publishes the server image to GHCR. On the server: `docker compose pull && docker compose up -d` |
| Secrets | A `.env` file on the server only, never in the repository |

**Check-ins:** the app checks in at startup and then every 5 minutes, and sends problem events immediately. Records kept are the volunteer's name and optional phone number,
ward, app version, start and stop times, and events (for example, camera dropped, VB-CABLE missing).
They are visible only to that stake's STSs and are **deleted after 90 days**. The app shows a privacy notice.
**Dashboard:** each ward shows "Live now", "Last used … by …", or "Problems", with an event log.

## 9. Repository and license

- A public GitHub repository under your account, which can be moved to an organization later. **MIT license.**
- Monorepo: `app/` (Windows), `vcam/` (DirectShow filter), `server/`, `admin/`, `docs/`.
- Required notices:
  - the NDI® trademark notice, a link to ndi.video, and the NDI license file;
  - a VB-CABLE donationware credit;
  - a statement that ChapelCast is not an official product of the Church. No Church logos are used.
- Hymn audio is never stored in the repository.
- **Development loop:** GitHub Actions builds the Windows installer on every push. You test at the building.
  Later, Remote Control can connect a Claude session to your Windows machine for hands-on debugging.

## 10. Milestones

1. **Video and audio pipeline:** NDI discovery, then the P200 image appears in "ChapelCast Camera" in Zoom, with audio through VB-CABLE.
2. **Ward operator screen:** the mockup screen, with the sacrament screen (picture slideshow or a looped video,
   chosen by the ward), fades, mute, "We'll be right back", the camera check and labelled presets. Until the
   server exists, settings and the library come from `Documents\ChapelCast\chapelcast-config.json` and `Media\`.
3. **Server and admin website:** sign-up and approval, buildings, chapels, wards, the sacrament image and video library, the stake code and the dashboard.
4. **Connect the app to the server:** first-run wizard, settings sync and check-ins.
5. **Installer and auto-update**, then a **pilot in one ward**.

## 11. Open items (facts to check, not decisions)

- Confirm on site that the Clear Touch RL 500 appears in NDI and responds to NDI camera control.
- Confirm that the P200 firmware stores presets 30–38 through NDI.
- Your GitHub username, for creating the repository.
- Send the IP Office permission request (expect about 45 days for a reply).
- Apply to the SignPath Foundation once the repository is public.
