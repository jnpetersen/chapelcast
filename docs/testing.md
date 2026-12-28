# Installing and testing ChapelCast

## Installing

1. Run **ChapelCast-Setup-x.y.z.exe**. Windows may say "Windows protected your PC" because the installer isn't signed
   yet: click **More info → Run anyway**. It needs an administrator.
2. ChapelCast opens its **Setup** window. Press **Install everything**.
   - **NDI Runtime:** its own installer opens. Accept the license and click through.
   - **VB-CABLE:** Windows asks for permission, and may ask whether to trust VB-Audio. Choose **Install**.
     If Setup says to restart the computer, do that and open ChapelCast again.
   - If a download is blocked at the building, use **Open download page**, or install both at home first.
   - The NDI Runtime is only for network (NDI) cameras. With a USB, built-in or capture-card camera, choose the camera
     first (step 3) and Setup skips it.
3. In Setup, choose the chapel camera. For a USB, built-in or capture-card camera, also choose where the chapel sound
   comes from.
4. In Zoom: video **ChapelCast Camera**, microphone **CABLE Output**, speaker = the **real** speakers or headphones,
   and turn on **Original sound for musicians**.

Settings and pictures belong to the Windows account in use, so set ChapelCast up in the account the volunteer uses.

**Updating:** click **Update available** in ChapelCast, or run the newer installer over the old one, with Zoom closed. Settings, pictures and videos are kept.
If you used a test build with `install.bat`, run its `uninstall.bat` as administrator first.

## Checklist

| # | Do | Expect |
|---|---|---|
| 1 | Open **Setup** | Three green ticks. No banner on the main screen once the camera is chosen. |
| 2 | Close and reopen ChapelCast | The camera connects by itself. After closing, Task Manager shows no ChapelCast. Opening it twice shows the one already open. |
| 3 | **Settings:** change preset names and numbers (31–39, for example), Save | The buttons change at once. At another building, that camera has its own names. If the buttons are missing, tick **Always show** in Settings. |
| 3a | Paste the webinar link in **Settings → Zoom webinar**, Save, press **Start Zoom** | Zoom opens the webinar **as host** (not as an attendee). The button says **Zoom is on** once Zoom uses ChapelCast Camera. |
| 4 | Press each preset | The camera moves. If every shot is one off, tick **This camera counts presets from 0**. |
| 5 | **Sacrament screen… → Add pictures or a video**, choose a photo | It appears, already selected. |
| 6 | Click several pictures, **Use this**, press **Sacrament** | They show in the numbered order, 20 s each. No camera sound. |
| 7 | Select a video, **Use this**, press **Sacrament** | It plays with its own sound and loops. |
| 8 | **Make a screen…**, choose a photo, drag the words, try the quick looks, **Save and use** | Zoom shows exactly the picture in the builder. |
| 9 | On that screen choose **⋯ → Edit this screen**, change a word, Save | The same screen is updated, not a second one. |
| 10 | During the sacrament, press a preset | The camera check moves. Zoom doesn't. |
| 11 | Press **Camera** | Crossfade back, and chapel sound returns. |
| 12 | Unplug the camera's network cable | "We'll be right back" within about 2 s. It comes back by itself. |
| 13 | Talk in the Zoom meeting from another device | It is **not** heard back in the meeting (no echo). |

### With a USB, built-in or capture-card camera

| # | Do | Expect |
|---|---|---|
| 1 | Choose it in **Setup** or **Settings**, and choose the sound | Picture within a few seconds, and the sound meter moves. The preset buttons go away. |
| 2 | Press **Sacrament** and talk near the microphone | The meter stays still: nothing from the chapel is heard. |
| 3 | Unplug the camera | "We'll be right back". Plug it in again: it returns by itself, within about 10 s. |

- Only one program can usually use a camera. In Zoom, always choose **ChapelCast Camera**, never the camera itself.
- **Echo:** a microphone also picks up the computer's speakers. Turn them down or use headphones.
- A capture card shows its own black or "no signal" picture when its HDMI cable is loose. ChapelCast can't tell that
  from a real picture, so it won't switch to "We'll be right back".
- **A capture card isn't listed:** ChapelCast lists the devices that Windows' own Camera app can use. Most USB capture
  cards work that way; some older or professional cards don't.

### Listening from another room

| # | Do | Expect |
|---|---|---|
| 1 | Open ChapelCast | **Listen on this computer** is off, every time. |
| 2 | Press it | A warning. Nothing plays until you agree. It asks once each time ChapelCast is started. |
| 3 | Press **Mute**, then **Sacrament** | You still hear the chapel. Zoom doesn't. |
| 4 | Stop listening while on **Camera** | Zoom still hears the chapel. |
| 5 | Unplug the headphones you chose in **Settings** | Listening stops. It doesn't move to the speakers. |

## If something is wrong

- **Zoom doesn't list ChapelCast Camera:** Setup → ChapelCast Camera → Install for me, then restart Zoom.
- **Echo in the meeting:** Windows made VB-CABLE the default speaker. Setup shows a warning with a button to fix it.
- **"iPhone HEIC photo":** open it in the Photos app and save it as JPG.
- **Anything else:** Status → Open log folder, and send the newest file.
