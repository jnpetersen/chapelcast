# ChapelCast – v1 Plan (Ward edition)

ChapelCast is a free, open-source Windows app for wards of The Church of Jesus Christ
of Latter-day Saints. Volunteers use it to run sacrament-meeting Zoom broadcasts.
It feeds an NDI chapel camera into Zoom and switches to a sacrament screen with
hymns at the press of one button. A companion web service lets Stake Technology
Specialists (STSs) manage the settings for every ward in their stake.

*ChapelCast is not an official product of the Church.*

---

## 1. Scope

| In v1 (Ward edition) | Deferred to v2 (Stake edition) and later |
|---|---|
| NDI camera source (BirdDog P200, Clear Touch RL 500) | HDMI capture, split screen and picture-in-picture |
| Sacrament screen: still image plus hymn playlist | Other media such as MP4s and musical-number videos |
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
  hymn packs and the dashboard. The STS can invite other STSs or assistants to the stake.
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
| Sacrament | Hymn audio only. Camera audio is fully cut. |
| "We'll be right back" | Silence |
| Mute (any source) | Silence |

- Video and audio fade together over **0.5–1 s** (the STS can adjust this). Hymns fade out over about 2 s when switching back to Camera.
- **Camera audio is never a fallback.** If hymn playback fails, the result is silence.
- The camera stays connected in the background during the sacrament, so switching back is instant.
- If the camera drops, the app shows "We'll be right back" (the STS's image with configurable text) and keeps reconnecting.
  It returns to the camera automatically when the camera comes back, unless the sacrament screen is active.
- **Output:** 1920×1080 at 30 fps. The virtual camera offers 1080p and 720p.

## 5. Sacrament screen and hymns

- The STS uploads **approved still images**. The server resizes them to 1920×1080. Each ward chooses one, or
  gets the only one automatically. The choice is stored on the server for the whole ward.
- A small caption at the bottom shows the current **hymn number and title**. It is on by default, and the STS can turn it off.
- **Hymn packs:** the STS downloads MP3s manually from the Church music site, which the terms of use allow
  for use in a calling, and uploads them. The server reads each hymn's number and title from the file's
  built-in tags or its name, and the STS can edit them. The app downloads the pack ahead of time. Playback is shuffled, with volume
  evened out and crossfades between hymns.
- The app makes **no automated requests to churchofjesuschrist.org** until the Church's IP Office grants permission
  (see `ip-office-permission-request.md`). If permission is granted, the app will fetch the
  Sacrament section and sacrament-tagged hymns from the music API (`AUDIO_ACCOMPANIMENT` assets).

## 6. Buildings, chapels and cameras

```
Stake ─┬─ Building ─┬─ Chapel A ── Camera (NDI source name, presets 30–38 with labels)
       │            └─ Chapel B ── Camera
       └─ Ward ── home chapel, chosen sacrament background
```

- A Ward app uses **only its home chapel's camera**.
- Stake buildings may have 2 cameras. Assigning several cameras for stake conference is a v2 (Stake edition) feature.
- Presets are recalled with the NDI SDK (`NDIlib_recv_ptz_recall_preset`, preset numbers 0–99).
  v1 has no camera-specific HTTP or VISCA control.
- Real security for camera control depends on the network (for example, a camera VLAN). NDI itself has no authentication.

## 7. Windows app architecture

| Area | Choice |
|---|---|
| Language and interface | C++20, **Qt 6** (Qt Quick/QML). Scenes are QML, and frames are rendered offscreen. |
| NDI | NDI SDK, loaded at runtime from the user-installed **NDI Runtime**, which we do not redistribute |
| Media decoding | FFmpeg (LGPL build) for MP3s and images |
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
| Storage | Uploaded images and hymn packs on server storage, with nightly backups |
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
2. **Ward operator screen:** the mockup screen working with a local image and MP3s, including fades, mute,
   "We'll be right back" and presets.
3. **Server and admin website:** sign-up and approval, buildings, chapels, wards, backgrounds, hymn packs, the stake code and the dashboard.
4. **Connect the app to the server:** first-run wizard, settings sync and check-ins.
5. **Installer and auto-update**, then a **pilot in one ward**.

## 11. Open items (facts to check, not decisions)

- Confirm on site that the Clear Touch RL 500 appears in NDI and responds to NDI camera control.
- Confirm that the P200 firmware stores presets 30–38 through NDI.
- Your GitHub username, for creating the repository.
- Send the IP Office permission request (expect about 45 days for a reply).
- Apply to the SignPath Foundation once the repository is public.
