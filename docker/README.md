# docker

An Ubuntu 26.04 container to build and test the srf stack with GCC, and to see the Linux simulator / viewers from a browser on a Mac.

- GCC 15, CMake 4, Ninja
- Qt6 Core/Gui/Widgets (QPA offscreen, xcb)
- Xvfb + openbox + x11vnc + noVNC (a desktop in the browser), scrot for screenshots

Sources are not baked into the image: the host `srf-examples/` checkout (with `git submodule update --init`) is mounted at `/workspace`. The default working directory is `/workspace/srf-libs/srf`.

## 1. Image

```bash
# from srf-examples/
./docker/build.sh
```

`docker-compose.yml` defines the `srf`, `srf-viz-web` and `srf-vnc` services on the `srf:ubuntu-26.04` image.

## 2. Build + test (headless)

```bash
./docker/compile.sh RelWithDebInfo --clean
```

Inside the container (`/workspace/srf-libs/srf`) this runs a workspace build of srf — srf-engine, srf-viz and srf-simulator next to it are built too — and its tests:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=g++
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

## 3. Web viewer (browser)

```bash
./docker/web.sh          # → http://localhost:8080/
```

Builds the `default-ws` robot engine with fake hardware and its web viewer inside the container (under `/tmp`, so the host's `build-mac/` and `build/` folders are not touched), then starts both.

## 4. Simulator + Qt viewer through noVNC

```bash
./docker/vnc.sh          # → http://localhost:6080/vnc.html?autoconnect=1&resize=scale
```

Starts Xvfb, openbox, x11vnc and noVNC, builds the srf workspace if needed and runs the srf-simulator demo (`build/simulator/srf_simulator`).

## 5. Shell

```bash
./docker/shell.sh
```
