# ChapelCast

ChapelCast is a free, open-source Windows app for ward and stake technology volunteers. It sends an NDI chapel
camera into Zoom as a webcam called **ChapelCast Camera**. It sends the camera's audio into Zoom as a microphone,
through [VB-CABLE](https://vb-audio.com/Cable/). With one button, it switches to a reverent sacrament screen
with hymns, so the sacrament is never broadcast.

> **ChapelCast is not an official product of The Church of Jesus Christ of Latter-day Saints.**
> It is a volunteer project, and it is not affiliated with or endorsed by the Church.

**Status:** milestone 2 of 5 (volunteer screen and sacrament screen; settings from a local file until the
server exists). See [`docs/PLAN.md`](docs/PLAN.md) and the [milestone 2 test checklist](docs/milestone-2-testing.md)
([milestone 1](docs/milestone-1-testing.md) covers first-time install and Zoom setup).

## Repository layout

| Folder | What it is |
|---|---|
| `app/` | The Windows app (C++20, Qt 6 / QML) |
| `core/` | Platform-neutral video and audio logic, unit-tested on every push |
| `vcam/` | **ChapelCast Camera**, a DirectShow virtual webcam based on [softcam](https://github.com/tshino/softcam) (MIT) |
| `third_party/ndi/` | NDI SDK headers (MIT-licensed headers only; the runtime is installed by the user) |
| `packaging/` | Install scripts (the real installer arrives in milestone 5) |
| `server/`, `admin/` | STS web service and admin site (milestone 3) |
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
- [NDI Runtime / NDI Tools](https://ndi.video/tools/)
- [VB-CABLE](https://vb-audio.com/Cable/) (donationware; please support VB-Audio)

## License

[MIT](LICENSE). Third-party notices are in [NOTICE.md](NOTICE.md).
NDI® is a registered trademark of Vizrt NDI AB.
