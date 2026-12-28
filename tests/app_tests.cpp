// Tests for the app logic that needs Qt but no window. Same tiny style as core_tests.cpp.
#include "Config.h"
#include "DesignRenderer.h"
#include "DeviceChoice.h"
#include "MediaImport.h"
#include "SingleInstance.h"
#include "Updater.h"

#include <QCoreApplication>
#include <QThread>

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QTemporaryDir>

#include <cstdio>

static int g_failures = 0;
#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
      ++g_failures;                                                       \
    }                                                                     \
  } while (0)

static void touch(const QString& path, const QByteArray& content = "x") {
  QFile f(path);
  CHECK(f.open(QIODevice::WriteOnly));
  f.write(content);
}

static void testConfigRoundTrip() {
  AppConfig c = AppConfig::defaults();
  c.wardName = "Riverside";
  c.library = {{"a", "Table", "a.jpg", false, true, "d1"}, {"b", "Music", "b.mp4", true, false, ""}};
  c.chosen = {"a"};
  QString err;
  const AppConfig r = AppConfig::parse(c.toBytes(), &err);
  CHECK(err.isEmpty());
  CHECK(r.toBytes() == c.toBytes());
  CHECK(r.library.size() == 2 && r.library[0].hasText && r.library[0].design == "d1" && r.library[1].video);

  AppConfig::parse("{ \"ward\": ", &err);
  CHECK(!err.isEmpty());
}

static void testVersion1File() {
  const QByteArray v1 = R"({"stake":{"name":"S","sacramentText":"Words","slideSeconds":30},
    "ward":{"name":"W","building":"B"},
    "camera":{"ndiName":"CAM","presets":[{"label":"Pulpit","number":31}]},
    "library":{"images":[{"id":"img1","file":"sacrament1.jpg","hasText":false},{"id":"p2","file":"two.jpg","hasText":true}],
               "videos":[{"id":"vid1","title":"V","file":"sacrament.mp4","size":0}]},
    "wardChoice":{"type":"images","images":[]}})";
  AppConfig c = AppConfig::parse(v1);
  CHECK(c.sacramentText == "Words" && c.slideSeconds == 30 && c.wardName == "W" && c.cameraNdiName == "CAM");
  CHECK(c.sharedPresets && c.sharedPresets->size() == 1 && c.sharedPresets->at(0).number == 31);
  CHECK(c.library.size() == 3 && c.library[2].video && c.library[2].title == "V");
  CHECK(c.chosen == QStringList({"img1", "p2"}));  // "none listed" meant all

  // The example entries that never had files disappear; a chosen file that is really gone stays (and warns).
  QTemporaryDir dir;
  CHECK(c.syncWithFolder(dir.path()));
  CHECK(c.library.size() == 1 && c.chosen == QStringList({"p2"}));

  const AppConfig v = AppConfig::parse(R"({"library":{"videos":[{"id":"x","file":"x.mp4"}]},"wardChoice":{"type":"video","video":"x"}})");
  CHECK(v.chosen == QStringList({"x"}) && v.library[0].title == "x");
}

static void testZoomLink() {
  const auto f = &AppConfig::findZoomLink;
  CHECK(f(" https://zoom.us/j/123456789?pwd=aBc.1 ") == "https://zoom.us/j/123456789?pwd=aBc.1");
  CHECK(f("https://us02web.zoom.us/s/123456789") == "https://us02web.zoom.us/s/123456789");
  CHECK(f("Hi,\nJoin from a PC: (https://us06web.zoom.us/j/99?pwd=x).\nOr phone: +1 555") == "https://us06web.zoom.us/j/99?pwd=x");
  for (const char* bad : {"", "123 456 789", "http://zoom.us/j/1", "https://zoom.us.example.com/j/1", "https://evilzoom.us/j/1",
                          "https://example.com/https/zoom.us/j/1", "https://zoom.us/profile", "file:///c:/x.exe"})
    CHECK(f(QLatin1String(bad)).isEmpty());
  AppConfig c;
  c.zoomLink = "https://zoom.us/j/1";
  CHECK(AppConfig::parse(c.toBytes()).zoomLink == c.zoomLink);
  CHECK(AppConfig::parse(R"({"ward":{"zoomLink":"file:///c:/x.exe"}})").zoomLink.isEmpty());
}

static void testPresetsPerCamera() {
  // Settings from before 0.4: one list for every camera. It goes to the camera in use, and only to that one.
  AppConfig c = AppConfig::parse(R"({"camera":{"ndiName":"HOME","presets":[{"label":"Organ","number":31}]},"library":[]})");
  CHECK(!c.adoptPresets("", true) && c.sharedPresets);  // no camera known yet: kept
  CHECK(AppConfig::parse(c.toBytes()).sharedPresets.has_value());
  CHECK(c.adoptPresets("HOME", true) && !c.sharedPresets && !c.adoptPresets("OTHER", true));
  CHECK(c.cameraSetup("HOME").presets.size() == 1 && c.cameraSetup("HOME").presets[0].label == "Organ" && c.cameraSetup("HOME").fromZero);
  CHECK(c.cameraSetup("OTHER").presets.size() == 9 && !c.cameraSetup("OTHER").fromZero);

  // Buttons only for cameras that can move, or when asked for.
  CHECK(!c.cameraSetup("HOME").showPresets());
  c.cameraSetups["HOME"].canMove = true;
  CameraSetup other;
  other.presets = {{"Pulpit", 4}};
  other.always = true;
  c.cameraSetups["OTHER"] = other;
  c.cameraSetups["EMPTY"].presets.clear();
  c.cameraSetups["EMPTY"].canMove = true;

  const AppConfig r = AppConfig::parse(c.toBytes());
  CHECK(r.toBytes() == c.toBytes() && !r.sharedPresets && r.cameraSetups.size() == 3);
  CHECK(r.cameraSetup("HOME").showPresets() && r.cameraSetup("HOME").presets[0].number == 31 && r.cameraSetup("HOME").fromZero);
  CHECK(r.cameraSetup("OTHER").showPresets() && r.cameraSetup("OTHER").presets[0].label == "Pulpit" && !r.cameraSetup("OTHER").canMove);
  CHECK(!r.cameraSetup("EMPTY").showPresets() && r.cameraSetup("EMPTY").presets.isEmpty());
}

static void testLibraryRules() {
  // Files outside the media folder are refused.
  const AppConfig bad = AppConfig::parse(R"({"library":[{"id":"a","file":"../../secret.jpg"},{"id":"b","file":"ok.jpg"},
    {"id":"c","file":"ok2.jpg","design":"..\/x"}]})");
  CHECK(bad.library.size() == 1 && bad.library[0].id == "b");

  QTemporaryDir dir;
  touch(dir.filePath("one.JPG"));
  touch(dir.filePath("clip.mp4"));
  touch(dir.filePath("notes.txt"));
  touch(dir.filePath("big.mp4.part"));
  AppConfig c;
  CHECK(c.syncWithFolder(dir.path()));
  CHECK(c.library.size() == 2);
  CHECK(!c.syncWithFolder(dir.path()));  // nothing new the second time
  QString picture, video;
  for (const auto& m : c.library) (m.video ? video : picture) = m.id;
  CHECK(!picture.isEmpty() && !video.isEmpty());
  CHECK(c.validChoice({picture, "nope", picture}) == QStringList({picture}));
  CHECK(c.validChoice({picture, video}) == QStringList({video}));  // a video plays alone
  QFile::remove(dir.filePath("one.JPG"));
  c.chosen = {video};
  CHECK(c.syncWithFolder(dir.path()) && c.library.size() == 1);
}

static void testImport() {
  QTemporaryDir from, to;
  QImage img(40, 30, QImage::Format_RGB32);
  img.fill(Qt::red);
  CHECK(img.save(from.filePath("a.png")));
  touch(from.filePath("v.mp4"));
  touch(from.filePath("p.heic"));
  touch(from.filePath("fake.jpg"), "not a picture");
  touch(from.filePath("doc.pdf"));
  const QStringList in = {from.filePath("a.png"), from.filePath("v.mp4"), from.filePath("p.heic"),
                          from.filePath("fake.jpg"), from.filePath("doc.pdf"), from.filePath("gone.png")};
  auto r = MediaImport::copyInto(to.path(), in);
  CHECK(r.files == QStringList({"a.png", "v.mp4"}));
  CHECK(r.problems.size() == 4 && r.problems[0].contains("HEIC"));
  r = MediaImport::copyInto(to.path(), {from.filePath("a.png")});
  CHECK(r.files == QStringList({"a (2).png"}));
  r = MediaImport::copyInto(to.path(), {to.filePath("a.png")});  // already there: not copied again
  CHECK(r.files == QStringList({"a.png"}));
  CHECK(QDir(to.path()).entryList(QDir::Files).size() == 3);
}

static void testDevices() {
  using namespace DeviceChoice;
  // 1080p at a usable speed wins, even if it's compressed; a slow 1080p or a 4K mode doesn't.
  CHECK(bestMode({{640, 480, 30}, {1920, 1080, 5}, {1280, 720, 10}, {1920, 1080, 30, true}, {3840, 2160, 30}}) == 3);
  CHECK(bestMode({{1920, 1080, 60}, {1920, 1080, 30, true}, {1920, 1080, 30}}) == 2);
  CHECK(bestMode({{640, 480, 30}, {1280, 720, 30}, {960, 720, 30}}) == 1);
  CHECK(bestMode({{3840, 2160, 30}, {640, 480, 30}}) == 0);
  CHECK(bestMode({{1280, 720, 10}, {640, 480, 15}}) == 0);
  CHECK(bestMode({}) == -1);

  // Another USB port gives another id: found by name, unless two devices share it.
  const QList<LocalDevice> cams{{"a", "Logitech BRIO"}, {"b", "USB Video"}, {"c", "USB Video"}};
  CHECK(find(cams, "b", "USB Video") == 1 && find(cams, "x", "Logitech BRIO") == 0);
  CHECK(find(cams, "x", "USB Video") == -1 && find(cams, "", "") == -1);

  // A device's own sound is found; anything uncertain is left to the person.
  const QList<LocalDevice> mics{{"1", "Microphone Array (Realtek(R) Audio)"}, {"2", "Microphone (Logitech BRIO)"},
                                {"3", "Digital Audio Interface (Cam Link 4K)"}, {"4", "Line In (USB Audio Device)"}};
  CHECK(soundFor("Logitech BRIO", mics) == 1);
  CHECK(soundFor("Cam Link 4K", mics) == 2);
  CHECK(soundFor("Integrated Camera", mics) == -1);
  CHECK(soundFor("USB Video", mics) == -1);
  CHECK(soundFor("Logitech BRIO", {{"1", "Microphone (Logitech BRIO)"}, {"2", "Microphone (2- Logitech BRIO)"}}) == -1);
  CHECK(isOurOwn("ChapelCast Camera") && isOurOwn("CABLE Output (VB-Audio Virtual Cable)") && !isOurOwn("Logitech BRIO"));

  AppConfig c;
  c.localCamera = true;
  c.localCameraId = "id";
  c.localCameraName = "Logitech BRIO";
  c.soundId = "2";
  c.soundName = "Microphone (Logitech BRIO)";
  c.cameraNdiName = "CAM";
  const AppConfig back = AppConfig::parse(c.toBytes());
  CHECK(back.localCamera && back.localCameraId == "id" && back.localCameraName == c.localCameraName);
  CHECK(back.soundId == "2" && back.soundName == c.soundName && back.cameraNdiName == "CAM");
  CHECK(!AppConfig::parse(R"({"version":2,"camera":{"ndiName":"CAM"}})").localCamera);  // 0.3.0 file
}

static void testUpdates() {
  const auto release = [](const char* tag, const char* version, const char* extra = "", const char* host = "https://github.com/jnpetersen/chapelcast/releases/download/") {
    return QStringLiteral(R"({"tag_name":"%1","body":" Notes %2 ","draft":false,"prerelease":false%3,"assets":[{"name":"notes.txt"},
      {"name":"ChapelCast-Setup-%2.exe","size":123,"digest":"sha256:%4","browser_download_url":"%5%1/ChapelCast-Setup-%2.exe"}]})")
        .arg(QLatin1String(tag), QLatin1String(version), QLatin1String(extra), QString(64, QLatin1Char('a')), QLatin1String(host));
  };
  const auto newest = [](const QStringList& releases, const char* current) {
    return Updater::newest("[" + releases.join(QLatin1Char(',')).toUtf8() + "]", QLatin1String(current));
  };
  const Release r = newest({release("v0.4.0", "0.4.0"), release("v0.10.0", "0.10.0"), release("v0.5.0", "0.5.0")}, "0.4.0");
  CHECK(r.version == "0.10.0" && r.notes == "Notes 0.10.0" && r.size == 123 && r.sha256.size() == 64 && r.url.endsWith("/v0.10.0/ChapelCast-Setup-0.10.0.exe"));
  // The first release was tagged v2.0 but holds 0.2.0: not newer.
  CHECK(newest({release("v2.0", "0.2.0")}, "0.4.0").version.isEmpty());
  CHECK(newest({release("v0.4.0", "0.4.0")}, "0.4.0").version.isEmpty());
  CHECK(newest({release("v0.5.0", "0.5.0", R"(,"prerelease":true)")}, "0.4.0").version.isEmpty());
  CHECK(newest({release("v0.5.0", "0.5.0", R"(,"draft":true)")}, "0.4.0").version.isEmpty());
  CHECK(newest({release("v0.5.0", "0.5.0", "", "https://example.com/")}, "0.4.0").version.isEmpty());
  // Published, but the installer isn't attached yet; or no fingerprint; or not an answer at all.
  CHECK(Updater::newest(R"([{"tag_name":"v0.5.0","assets":[]}])", "0.4.0").version.isEmpty());
  CHECK(Updater::newest(R"([{"assets":[{"name":"ChapelCast-Setup-0.5.0.exe","browser_download_url":"https://github.com/jnpetersen/chapelcast/releases/download/x"}]}])", "0.4.0").version.isEmpty());
  CHECK(Updater::newest("<html>", "0.4.0").version.isEmpty());
}

static void testSingleInstance() {
  const QString name = QStringLiteral("ChapelCast-test-%1").arg(QCoreApplication::applicationPid());
  int shown = 0;
  {
    SingleInstance first(name);
    CHECK(first.claim());
    QObject::connect(&first, &SingleInstance::showRequested, [&] { ++shown; });
    bool second = true;
    QThread* t = QThread::create([&] { second = SingleInstance(name).claim(); });
    t->start();
    while (!t->isFinished()) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    delete t;
    CHECK(!second && shown == 1);
    // One that hangs (it doesn't handle events here) doesn't keep people out for ever.
    CHECK(SingleInstance(name).claim(100));
  }
  SingleInstance later(name);
  CHECK(later.claim());
}

static int brightness(const QImage& i, int x, int y) { return qGray(i.pixel(x, y)); }

static void testDesign() {
  const QSize full(1920, 1080);
  QVariantMap d = DesignRenderer::defaultDesign("MMMM");
  d["bgColor"] = "#808080";
  QList<QRectF> rects;
  const QImage img = DesignRenderer::render(d, full, &rects);
  CHECK(img.size() == full && rects.size() == 1);
  CHECK(std::abs(rects[0].center().x() - 0.5) < 0.01 && std::abs(rects[0].center().y() - 0.5) < 0.01);
  CHECK(std::abs(brightness(img, 5, 5) - 128) <= 1);

  // White text and a dark shadow both show up around the middle.
  int lightest = 0, darkest = 255;
  const QRect r(qRound(rects[0].x() * 1920), qRound(rects[0].y() * 1080), qRound(rects[0].width() * 1920), qRound(rects[0].height() * 1080));
  for (int y = r.top(); y < r.bottom(); y += 2)
    for (int x = r.left(); x < r.right(); x += 2) {
      lightest = std::max(lightest, brightness(img, x, y));
      darkest = std::min(darkest, brightness(img, x, y));
    }
  CHECK(lightest > 240 && darkest < 90);

  // Without the shadow nothing is darker than the background.
  QVariantMap layer = d["layers"].toList()[0].toMap();
  layer["shadow"] = false;
  d["layers"] = QVariantList{layer};
  const QImage plain = DesignRenderer::render(d, full);
  darkest = 255;
  for (int y = r.top(); y < r.bottom(); y += 2)
    for (int x = r.left(); x < r.right(); x += 2) darkest = std::min(darkest, brightness(plain, x, y));
  CHECK(darkest >= 126);

  // The editor preview and the final picture put the text in the same place, wrapped the same way.
  layer["text"] = "Sacrament in progress, please wait quietly for the ordinance to finish";
  layer["width"] = 0.5;
  d["layers"] = QVariantList{layer};
  QList<QRectF> big, small;
  DesignRenderer::render(d, full, &big);
  DesignRenderer::render(d, QSize(800, 450), &small);
  CHECK(std::abs(big[0].height() - small[0].height()) < 0.03 && std::abs(big[0].width() - small[0].width()) < 0.03);

  // A photo fills the picture, and bad values are harmless.
  QTemporaryDir dir;
  QImage photo(300, 900, QImage::Format_RGB32);
  photo.fill(Qt::white);
  CHECK(photo.save(dir.filePath("p.png")));
  d["background"] = dir.filePath("p.png");
  d["layers"] = QVariantList{};
  CHECK(brightness(DesignRenderer::render(d, full), 3, 3) > 250);
  d["fill"] = false;
  CHECK(std::abs(brightness(DesignRenderer::render(d, full), 3, 3) - 128) <= 1);  // whole photo, colour at the sides
  d["zoom"] = "junk";
  d["layers"] = QVariantList{QVariantMap{{"text", "x"}, {"size", -5}, {"shadowBlur", 1e9}, {"x", 99}}, QVariantMap{}};
  CHECK(!DesignRenderer::render(d, QSize(320, 180)).isNull());
}

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  testConfigRoundTrip();
  testVersion1File();
  testZoomLink();
  testPresetsPerCamera();
  testLibraryRules();
  testImport();
  testDevices();
  testUpdates();
  testSingleInstance();
  testDesign();
  if (g_failures) {
    std::printf("%d check(s) failed\n", g_failures);
    return 1;
  }
  std::printf("all app tests passed\n");
  return 0;
}
