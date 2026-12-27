# ChapelCast

ChapelCast is a free, open-source Windows app for volunteers who run chapel Zoom broadcasts. It sends the chapel
camera (NDI, USB, built-in, or HDMI through a capture card) into Zoom as a webcam called **ChapelCast Camera**, with the camera's sound as a microphone. With one button it
switches to a reverent sacrament screen, so the sacrament is never broadcast. The sacrament screen can be any picture,
slideshow or video, or one you make in the app from a photo and your own words.

It is a **standalone** app: no account, no server. Everything stays on the computer.

> **ChapelCast is not an official product of The Church of Jesus Christ of Latter-day Saints.**
> It is a volunteer project, and it is not affiliated with or endorsed by the Church.

**To install:** get `ChapelCast-Setup-*.exe` from [Releases](https://github.com/jnpetersen/chapelcast/releases). It
installs or links to the two other things it needs. See [installing and testing](docs/testing.md) and the
[plan](docs/PLAN.md).

## Repository layout

| Folder | What it is |
|---|---|
| `app/` | The Windows app (C++20, Qt 6 / QML) |
| `core/` | Platform-neutral video and audio logic, unit-tested on every push |
| `vcam/` | **ChapelCast Camera**, a DirectShow virtual webcam based on [softcam](https://github.com/tshino/softcam) (MIT) |
| `third_party/ndi/` | NDI SDK headers (MIT-licensed headers only) |
| `packaging/` | The Windows installer (Inno Setup) |
| `docs/` | Plan, test checklists, correspondence drafts |

## Building

Every push is built by GitHub Actions. Download the Windows build from the run's **Artifacts**.

Local Windows build (Visual Studio 2022, Qt 6.8 with Qt Multimedia, CMake, Ninja):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

On Linux or macOS, the core library and tests build, and the app runs with the virtual camera disabled.
This is useful for UI work.

## Requirements on the computer

- Windows 10 22H2 or newer (x64), on wired Ethernet
- [NDI Runtime](https://ndi.video/tools/) and [VB-CABLE](https://vb-audio.com/Cable/) (donationware; please support
  VB-Audio). ChapelCast's Setup window installs both for you. [Why they are separate](docs/PLAN.md#4-software-chapelcast-cant-include).

## License

[MIT](LICENSE). Third-party notices are in [NOTICE.md](NOTICE.md).
NDI® is a registered trademark of Vizrt NDI AB.
