find_package(Qt6 6.4 REQUIRED COMPONENTS Quick QuickControls2 Multimedia)
qt_standard_project_setup()

qt_add_executable(ChapelCast WIN32
  src/main.cpp
  src/AppController.cpp src/AppController.h
  src/AudioOutput.cpp src/AudioOutput.h
  src/Config.cpp src/Config.h
  src/MediaSource.cpp src/MediaSource.h
  src/NdiFinder.cpp src/NdiFinder.h
  src/NdiLibrary.cpp src/NdiLibrary.h
  src/NdiReceiver.cpp src/NdiReceiver.h
  src/OutputEngine.cpp src/OutputEngine.h
  src/PreviewItem.cpp src/PreviewItem.h
  src/SacramentSource.cpp src/SacramentSource.h
  src/VirtualCamera.cpp src/VirtualCamera.h)

qt_add_qml_module(ChapelCast
  URI ChapelCast
  VERSION 1.0
  RESOURCE_PREFIX /qt/qml
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/ChapelCast
  QML_FILES qml/Main.qml qml/StatusWindow.qml qml/SacramentPanel.qml)

target_include_directories(ChapelCast PRIVATE src)
target_include_directories(ChapelCast SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/ndi/include)
target_compile_definitions(ChapelCast PRIVATE CHAPELCAST_VERSION="${PROJECT_VERSION}")
target_link_libraries(ChapelCast PRIVATE chapelcast_core Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia)
if(WIN32)
  target_link_libraries(ChapelCast PRIVATE winmm advapi32)
  set_target_properties(ChapelCast PROPERTIES OUTPUT_NAME ChapelCast)
endif()

install(TARGETS ChapelCast RUNTIME DESTINATION .)
