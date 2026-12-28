<img src="docs/images/icon.png" alt="" width="96">

# ChapelCast

**A free Windows app for the volunteers who run chapel broadcasts on Zoom.** Your chapel camera goes into Zoom as an
ordinary webcam, with its sound as a microphone. One button switches to a reverent sacrament screen, and one button
switches back.

### [⬇ Download ChapelCast for Windows](https://github.com/jnpetersen/chapelcast/releases)

Choose the file named **ChapelCast-Setup-….exe** from the newest version. Windows 10 (22H2) or Windows 11, 64-bit.

![The ChapelCast window: a large picture of what Zoom sees, with Camera, Sacrament and Mute buttons beside it and camera preset buttons below](docs/images/main.png)

> **ChapelCast is not an official product of The Church of Jesus Christ of Latter-day Saints.**
> It is a volunteer project, and it is not affiliated with or endorsed by the Church.

## What it does

- **Camera, Sacrament, Mute.** Three big buttons, and always a picture of exactly what Zoom sees.
- **The sacrament stays private.** While the sacrament screen is on, neither the camera's picture nor its sound goes
  to Zoom.
- **Works with the camera you have:** NDI network cameras, USB webcams, a laptop's built-in camera, or HDMI through a
  capture card.
- **Preset buttons** for NDI cameras that can move. Each camera keeps its own button names, so one laptop can serve
  several buildings.
- **Start Zoom** opens your ward's webinar with one click.
- **If the camera drops out,** Zoom shows "We'll be right back" and the picture returns by itself.
- **Listen from another room** on your own speakers or headphones, without changing what Zoom hears.
- **No account and no server.** Your settings, pictures and videos stay on your computer.

![During the sacrament: Zoom sees a sunrise with the words Sacrament in Progress, while a small camera check shows the operator the chapel](docs/images/sacrament.png)

### Choose or make your sacrament screen

Use a picture, several pictures in turn, or a video. Or make a screen in the app from a photo and your own words.

![The screen builder: a photo with words that can be dragged, and controls for font, size, color and shadow](docs/images/builder.png)

## Install

1. **Download** the installer with the link above and run it. Windows may say *"Windows protected your PC"*, because the
   installer isn't signed yet. Click **More info**, then **Run anyway**.
2. **Setup** opens in ChapelCast. Click **Install for me** for anything that is missing:
   - [VB-CABLE](https://vb-audio.com/Cable/) carries the sound into Zoom. It is donationware; please consider supporting
     VB-Audio.
   - The [NDI Runtime](https://ndi.video/tools/) is needed only for NDI network cameras.
3. **Choose your camera.**
4. **Save your Zoom link** in **Settings → Zoom webinar**. Use a webinar scheduled as a **recurring webinar with no end
   date** (**No Fixed Time** in Zoom), so the link stays the same every week. **Start Zoom** then opens it. Zoom must be
   signed in as the webinar's host.
5. **In Zoom,** choose the camera **ChapelCast Camera** and the microphone **CABLE Output**. Keep your real speakers or
   headphones as the speaker, and turn on **Original sound for musicians**.

Try it in a private Zoom meeting before Sunday. The [test checklist](docs/testing.md) covers what to look at.

## Updates

ChapelCast tells you when there is a new version. Click **Update available**, then **Update now**: it downloads,
installs and opens again in about a minute, and keeps your settings. It never updates by itself, or while Zoom is using it.

Version 0.3 and older can't do this yet. Download and install the new version over the old one, once.

## Help

- **Zoom doesn't list ChapelCast Camera:** close Zoom completely and open it again.
- **The camera isn't found:** NDI cameras must be on the same network as the computer, preferably with both on a cable.
- **A camera that moves has no preset buttons:** in **Settings**, tick **Always show the preset buttons for this camera**.
- **Something else?** [Open an issue](https://github.com/jnpetersen/chapelcast/issues) and say what happened. The log
  files (**Status → Open log folder**) help; they contain camera and file names, so look before you share them publicly.

---

## For developers

ChapelCast is [MIT-licensed](LICENSE) C++20 with Qt 6 (QML). [docs/PLAN.md](docs/PLAN.md) explains the design and
[why NDI and VB-CABLE are separate](docs/PLAN.md#4-software-chapelcast-cant-include).

| Folder | What it is |
|---|---|
| `app/` | The Windows app |
| `core/` | Platform-neutral video and audio logic |
| `vcam/` | **ChapelCast Camera**, a DirectShow virtual webcam based on [softcam](https://github.com/tshino/softcam) (MIT) |
| `third_party/ndi/` | NDI SDK headers (MIT-licensed headers only) |
| `packaging/` | The Windows installer (Inno Setup) |
| `docs/` | Plan, test checklist, correspondence drafts |

```bat
:: Visual Studio 2022, Qt 6.8 with Qt Multimedia, CMake, Ninja
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

The app also runs on Linux and macOS without the virtual camera, which is useful for UI work. GitHub Actions builds and
tests every push on Windows; the installer is in the run's **Artifacts**.

### Publishing a version

1. Raise the version in `CMakeLists.txt` and push to `main`.
2. On GitHub: **Actions → build → Run workflow**, tick **Publish this version**, write what's new, **Run workflow**.

After the tests pass, the release appears and installed copies offer the update.

## License

[MIT](LICENSE). Third-party notices are in [NOTICE.md](NOTICE.md). NDI® is a registered trademark of Vizrt NDI AB.
