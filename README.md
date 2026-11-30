# archforge

An early-stage 3D game engine in C++20.

Status: early development. There is no stable API and no release. Breaking changes are normal.

## Targets

- Native: gcc 14, clang 19.
- WebAssembly: Emscripten 7.
- MSVC is not supported yet.

## Getting the code

Third-party libraries are git submodules, so clone with them:

    git clone --recursive git@github.com:arturianec100/archforge.git

If you already cloned without `--recursive`, run `git submodule update --init --recursive`.

## Documentation

- docs/README.md: map of the documentation, start here.
- AGENTS.md: rules for AI coding agents and the build and test commands.

## Modding (planned)

The plan is that mods are written by giving an LLM the module documents and header files from
this repository. This is not possible yet.
