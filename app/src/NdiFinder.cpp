#include "NdiFinder.h"

#include "NdiLibrary.h"

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcNdi)

NdiFinder::NdiFinder(QObject* parent) : QObject(parent) {}

NdiFinder::~NdiFinder() { stop(); }

void NdiFinder::start() {
  if (running_ || !NdiLibrary::load()) return;
  running_ = true;
  thread_ = std::thread([this] { run(); });
}

void NdiFinder::stop() {
  running_ = false;
  if (thread_.joinable()) thread_.join();
}

void NdiFinder::run() {
  const NDIlib_v6* ndi = NdiLibrary::api();
  NDIlib_find_create_t settings;
  settings.show_local_sources = true;
  settings.p_groups = nullptr;
  settings.p_extra_ips = nullptr;
  NDIlib_find_instance_t finder = ndi->find_create_v2(&settings);
  if (!finder) {
    qCWarning(lcNdi) << "could not create NDI finder";
    running_ = false;
    return;
  }
  QStringList last;
  bool first = true;
  while (running_) {
    ndi->find_wait_for_sources(finder, 1000);
    uint32_t count = 0;
    const NDIlib_source_t* sources = ndi->find_get_current_sources(finder, &count);
    QStringList names;
    for (uint32_t i = 0; i < count; ++i) names << QString::fromUtf8(sources[i].p_ndi_name);
    names.sort(Qt::CaseInsensitive);
    if (first || names != last) {
      qCInfo(lcNdi) << "sources:" << names;
      last = names;
      first = false;
      emit sourcesChanged(names);
    }
  }
  ndi->find_destroy(finder);
}
