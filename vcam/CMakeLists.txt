# ChapelCast Camera: a DirectShow virtual camera, built from the vendored softcam (MIT) sources.
#
# Produces chapelcast_vcam.dll. The same DLL is:
#   * the DirectShow source filter that Zoom loads (registered with regsvr32), and
#   * the sender API (scCreateCamera / scSendFrame) the ChapelCast app uses to push frames.
# Build it once for x64 and once for x86 so both 64- and 32-bit apps can see the camera.

if(NOT WIN32)
  message(STATUS "vcam: skipped (Windows only)")
  return()
endif()

set(SOFTCAM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/softcam)

add_library(vcam_baseclasses STATIC
  ${SOFTCAM_DIR}/baseclasses/amfilter.cpp
  ${SOFTCAM_DIR}/baseclasses/amvideo.cpp
  ${SOFTCAM_DIR}/baseclasses/combase.cpp
  ${SOFTCAM_DIR}/baseclasses/dllentry.cpp
  ${SOFTCAM_DIR}/baseclasses/dllsetup.cpp
  ${SOFTCAM_DIR}/baseclasses/mtype.cpp
  ${SOFTCAM_DIR}/baseclasses/source.cpp
  ${SOFTCAM_DIR}/baseclasses/winutil.cpp
  ${SOFTCAM_DIR}/baseclasses/wxdebug.cpp
  ${SOFTCAM_DIR}/baseclasses/wxlist.cpp
  ${SOFTCAM_DIR}/baseclasses/wxutil.cpp)
target_include_directories(vcam_baseclasses PUBLIC ${SOFTCAM_DIR}/baseclasses ${SOFTCAM_DIR})
target_compile_definitions(vcam_baseclasses PUBLIC UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS
  $<$<CONFIG:Debug>:_DEBUG> $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)
target_link_libraries(vcam_baseclasses PUBLIC strmiids winmm)

add_library(vcam_core STATIC
  ${SOFTCAM_DIR}/softcamcore/DShowSoftcam.cpp
  ${SOFTCAM_DIR}/softcamcore/FrameBuffer.cpp
  ${SOFTCAM_DIR}/softcamcore/Misc.cpp
  ${SOFTCAM_DIR}/softcamcore/SenderAPI.cpp
  ${SOFTCAM_DIR}/softcamcore/Watchdog.cpp)
target_link_libraries(vcam_core PUBLIC vcam_baseclasses)

add_library(chapelcast_vcam SHARED chapelcast_vcam.cpp chapelcast_vcam.def)
target_link_libraries(chapelcast_vcam PRIVATE vcam_core ole32 oleaut32 uuid advapi32 user32)
target_include_directories(chapelcast_vcam PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

install(TARGETS chapelcast_vcam RUNTIME DESTINATION .)

# The DirectShow base classes predate strict conformance mode, and the DLL must load into any app
# (including 32-bit ones) without needing the Visual C++ runtime installed: use C++17, permissive
# mode and the static runtime for all three targets.
foreach(t vcam_baseclasses vcam_core chapelcast_vcam)
  set_target_properties(${t} PROPERTIES CXX_STANDARD 17 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  if(MSVC)
    target_compile_options(${t} PRIVATE /permissive /W3)
  endif()
endforeach()
