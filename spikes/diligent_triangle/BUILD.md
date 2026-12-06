Run these from the repository root.

**Native — configure and build both `spike_native` and `spike_native_baseline`:**
```sh
cmake -S spikes/diligent_triangle -B spikes/diligent_triangle/build/native_cmake -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE='-Os -DNDEBUG -g0' -DCMAKE_CXX_FLAGS_RELEASE='-Os -DNDEBUG -g0' && cmake --build spikes/diligent_triangle/build/native_cmake --parallel 8
```

**Web — configure, build `spike_baseline`, then attempt `spike_diligent`:**
```sh
cmake -S spikes/diligent_triangle -B spikes/diligent_triangle/build/emscripten_cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=/home/art/Portable/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake -DCMAKE_C_COMPILER=/home/art/Portable/emsdk/upstream/emscripten/emcc -DCMAKE_CXX_COMPILER=/home/art/Portable/emsdk/upstream/emscripten/em++ -DCMAKE_BUILD_TYPE=Release && cmake --build spikes/diligent_triangle/build/emscripten_cmake --target spike_baseline --parallel 8 && cmake --build spikes/diligent_triangle/build/emscripten_cmake --target spike_diligent --parallel 8
```

The web command builds the SDL3 baseline, then is expected to stop at the Diligent target’s known `std::char_traits<unsigned char>` compilation error.
