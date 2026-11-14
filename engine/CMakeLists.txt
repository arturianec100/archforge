# ---------------------------------------------------------------------------
# archforge::engine
#
# A single static library assembled from engine modules. Each module lives in
# engine/<module>/ and is added below with add_subdirectory(); its
# CMakeLists.txt calls af_engine_module() (see cmake/Functions.cmake):
#
#   engine/<module>/CMakeLists.txt         af_engine_module(SOURCES src/...)
#   engine/<module>/include/archforge/<module>/*.hpp
#   engine/<module>/src/*.cpp
#   engine/<module>/tests/CMakeLists.txt   af_add_module_tests(SOURCES ...)
# ---------------------------------------------------------------------------
add_library(archforge_engine STATIC
  src/engine.cpp
)
add_library(archforge::engine ALIAS archforge_engine)

target_compile_features(archforge_engine PUBLIC cxx_std_20)
target_link_libraries(archforge_engine
  PUBLIC
    Boost::headers
    af_reflect
  PRIVATE
    af_common_options
)

# Engine modules
