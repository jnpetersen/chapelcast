find_package(Qt6 6.4 REQUIRED COMPONENTS Quick QuickControls2 Multimedia Network)
qt_standard_project_setup()

qt_add_executable(ChapelCast WIN32
  src/main.cpp
  src/AppController.cpp src/AppController.h
  src/AudioDevices.cpp src/AudioDevices.h
  src/AudioOutput.cpp src/AudioOutput.h
  src/CameraFeed.h
  src/Config.cpp src/Config.h
  src/DesignRenderer.cpp src/DesignRenderer.h
  src/DeviceChoice.cpp src/DeviceChoice.h
  src/LocalCamera.cpp src/LocalCamera.h
  src/LocalListen.cpp src/LocalListen.h
  src/MediaImport.cpp src/MediaImport.h
  src/MediaSource.cpp src/MediaSource.h
  src/NdiFinder.cpp src/NdiFinder.h
  src/NdiLibrary.cpp src/NdiLibrary.h
  src/NdiReceiver.cpp src/NdiReceiver.h
  src/OutputEngine.cpp src/OutputEngine.h
  src/Prereqs.cpp src/Prereqs.h
  src/PreviewItem.cpp src/PreviewItem.h
  src/QtMedia.cpp src/QtMedia.h
  src/SacramentSource.cpp src/SacramentSource.h
  src/SingleInstance.cpp src/SingleInstance.h
  src/Updater.cpp src/Updater.h
  src/VirtualCamera.cpp src/VirtualCamera.h
  src/WinInstall.cpp src/WinInstall.h)

qt_add_qml_module(ChapelCast
  URI ChapelCast
  VERSION 1.0
  RESOURCE_PREFIX /qt/qml
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/ChapelCast
  QML_FILES
    qml/Main.qml
    qml/ActionButton.qml
    qml/CameraPicker.qml
    qml/DarkWindow.qml
    qml/DevicePick.qml
    qml/ScreenBuilder.qml
    qml/SacramentPanel.qml
    qml/SettingsWindow.qml
    qml/SetupWindow.qml
    qml/StatusWindow.qml
    qml/UpdateWindow.qml)

target_include_directories(ChapelCast PRIVATE src)
target_include_directories(ChapelCast SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/ndi/include)
target_compile_definitions(ChapelCast PRIVATE CHAPELCAST_VERSION="${PROJECT_VERSION}")
target_link_libraries(ChapelCast PRIVATE chapelcast_core Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Network)
if(WIN32)
  target_link_libraries(ChapelCast PRIVATE winmm advapi32 shell32 ole32 rstrtmgr wintrust crypt32
    Qt6::MultimediaPrivate)  # AudioDevices.cpp: fresh device list
  set_target_properties(ChapelCast PROPERTIES OUTPUT_NAME ChapelCast)
  configure_file(icon/chapelcast.rc.in ${CMAKE_CURRENT_BINARY_DIR}/chapelcast.rc @ONLY)
  target_sources(ChapelCast PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/chapelcast.rc)
endif()

install(TARGETS ChapelCast RUNTIME DESTINATION .)

# App logic that needs Qt but no window: settings (and old settings files), copying media in, and
# the screen builder's renderer.
if(CHAPELCAST_BUILD_TESTS)
  qt_add_executable(app_tests
    ${PROJECT_SOURCE_DIR}/tests/app_tests.cpp
    src/Config.cpp src/Config.h
    src/DesignRenderer.cpp src/DesignRenderer.h
    src/DeviceChoice.cpp src/DeviceChoice.h
    src/MediaImport.cpp src/MediaImport.h
    src/SingleInstance.cpp src/SingleInstance.h
    src/Updater.cpp src/Updater.h
    src/WinInstall.cpp src/WinInstall.h)
  target_include_directories(app_tests PRIVATE src)
  target_link_libraries(app_tests PRIVATE chapelcast_core Qt6::Quick Qt6::Network)
  if(WIN32)
    target_link_libraries(app_tests PRIVATE advapi32 shell32 ole32 rstrtmgr wintrust crypt32)
  endif()
  add_test(NAME app_tests COMMAND app_tests)
  if(NOT WIN32)  # on Windows the offscreen platform has no fonts
    set_tests_properties(app_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endif()

  qt_add_executable(local_camera_tests
    ${PROJECT_SOURCE_DIR}/tests/local_camera_tests.cpp
    src/AudioDevices.cpp src/AudioDevices.h
    src/DeviceChoice.cpp src/DeviceChoice.h
    src/LocalCamera.cpp src/LocalCamera.h
    src/QtMedia.cpp src/QtMedia.h)
  target_include_directories(local_camera_tests PRIVATE src)
  target_link_libraries(local_camera_tests PRIVATE chapelcast_core Qt6::Quick Qt6::Multimedia)
  if(WIN32)
    target_link_libraries(local_camera_tests PRIVATE Qt6::MultimediaPrivate)
  endif()
  add_test(NAME local_camera_tests COMMAND local_camera_tests)
  set_tests_properties(local_camera_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

  # Run by hand or by CI where the NDI Runtime is installed; passes without testing anything elsewhere.
  qt_add_executable(ndi_tests
    ${PROJECT_SOURCE_DIR}/tests/ndi_tests.cpp
    src/NdiLibrary.cpp src/NdiLibrary.h
    src/NdiReceiver.cpp src/NdiReceiver.h
    src/WinInstall.cpp src/WinInstall.h)
  target_include_directories(ndi_tests PRIVATE src)
  target_include_directories(ndi_tests SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/ndi/include)
  target_link_libraries(ndi_tests PRIVATE chapelcast_core Qt6::Gui)
  if(WIN32)
    target_link_libraries(ndi_tests PRIVATE advapi32 shell32 ole32 rstrtmgr wintrust crypt32)
  endif()
  add_test(NAME ndi_tests COMMAND ndi_tests)

  if(Qt6_VERSION VERSION_GREATER_EQUAL 6.8)  # older Qt can't hand us the video's sound
    qt_add_executable(media_tests
      ${PROJECT_SOURCE_DIR}/tests/media_tests.cpp
      src/MediaSource.cpp src/MediaSource.h
      src/QtMedia.cpp src/QtMedia.h)
    target_include_directories(media_tests PRIVATE src)
    target_include_directories(media_tests SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/ndi/include)
    target_link_libraries(media_tests PRIVATE chapelcast_core Qt6::Quick Qt6::Multimedia)
    add_test(NAME media_tests COMMAND media_tests ${PROJECT_SOURCE_DIR}/tests/data/tone.mp4)
    set_tests_properties(media_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
  endif()
endif()
