# Platform-neutral logic (pixel/audio conversion, ring buffers, rules). Builds and is unit-tested
# on any OS, including the Linux CI runner.
add_library(chapelcast_core STATIC
  src/VideoConvert.cpp
  src/Audio.cpp
  src/Blur.cpp
  src/Mixer.cpp)
target_include_directories(chapelcast_core PUBLIC include)
target_compile_features(chapelcast_core PUBLIC cxx_std_20)
