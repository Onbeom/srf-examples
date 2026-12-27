English · [한국어](onnxruntime_KO.md)

# ONNX Runtime GPU / CPU (RL Nav)

The RL driving controller ([rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)) runs `policy.onnx` with ONNX Runtime.
If a GPU provider is available, it uses CUDA. If not, or if CUDA fails to start, it falls back to CPU.

This doc covers how to install and check the CUDA provider, what happens when it fails, and where the code is.

## Default paths (code)

`build.sh` and `CMakeLists.txt` look for the ONNX Runtime root in this order:

1. `SRF_DEFAULT_WS_ONNXRUNTIME_ROOT` (environment variable)
2. `ONNXRUNTIME_ROOT` (environment variable)
3. `~/opt/onnxruntime-gpu/1.26.0`

`build.sh` passes the root to CMake only if the folder exists (`build.sh:70-74`). If no root is found, RL works only as the CPU fallback controller (`CMakeLists.txt`).

To turn RL off at build time, use `-DSRF_DEFAULT_WS_BUILD_RL_NAV=OFF` (`CMakeLists.txt:56`).

## Install

The steps below install the GPU version on a Linux PC.

### 1. Download the GPU ONNX Runtime

Use the NuGet GPU Linux package. A Python wheel has no C++ headers, so a C++ project needs the NuGet package.

```bash
mkdir -p ~/opt/onnxruntime-gpu && cd /tmp
curl -fL -o ort_gpu_linux.nupkg \
  https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.gpu.linux/1.26.0/microsoft.ml.onnxruntime.gpu.linux.1.26.0.nupkg

rm -rf ort_gpu_linux && mkdir ort_gpu_linux
cd ort_gpu_linux
unzip -q ../ort_gpu_linux.nupkg \
  'buildTransitive/native/include/*' 'runtimes/linux-x64/native/*'

root=~/opt/onnxruntime-gpu/1.26.0
mkdir -p "$root/include" "$root/lib" "$root/cuda"
cp buildTransitive/native/include/*.h "$root/include/"
cp runtimes/linux-x64/native/libonnxruntime.so "$root/lib/"
cp runtimes/linux-x64/native/libonnxruntime_providers_cuda.so "$root/lib/"
cp runtimes/linux-x64/native/libonnxruntime_providers_shared.so "$root/lib/"
ln -sf libonnxruntime.so "$root/lib/libonnxruntime.so.1"
```

```text
~/opt/onnxruntime-gpu/1.26.0/
├── include/       # 1.26.0 C/C++ headers
├── lib/           # libonnxruntime.so, providers_cuda.so, providers_shared.so
└── cuda/          # CUDA 12.x / cuDNN 9 library symlinks
```

### 2. Link the CUDA and cuDNN libraries

If the system has CUDA, you can use that path instead. The example below uses the CUDA 12.8 / cuDNN 9 that come with Isaac Sim, through symlinks.

```bash
LDP=<Isaac Sim install path>/exts/isaacsim.pip.nv/pip_prebundle/nvidia
root=~/opt/onnxruntime-gpu/1.26.0
for d in cublas cudnn curand cufft cuda_runtime cuda_nvrtc cuda_cupti cuda_nvtx; do
  for f in "$LDP/$d/lib"/*.so*; do
    [ -e "$f" ] && ln -sf "$f" "$root/cuda/$(basename "$f")"
  done
done
# If the CUDA 12 runtime is in another place, link it separately
ln -sf <path to libcudart.so.12> "$root/cuda/libcudart.so.12"
```

### 3. Put a CUDA RPATH on the CUDA provider library

When `libonnxruntime.so` `dlopen`s the provider, the provider's CUDA dependencies do not follow the executable's RPATH. The RPATH must be set on the provider itself.

```bash
# If patchelf is missing, install it in a venv
python3 -m venv /tmp/patchelf-venv
/tmp/patchelf-venv/bin/pip install patchelf

root=~/opt/onnxruntime-gpu/1.26.0
/tmp/patchelf-venv/bin/patchelf \
  --set-rpath '$ORIGIN/../cuda:$ORIGIN' \
  "$root/lib/libonnxruntime_providers_cuda.so"
```

### 4. Build

Run this from this folder. If the root folder exists, it is found automatically.

```bash
./build.sh simulator
./build.sh real
./build.sh tests
```

To use another ONNX Runtime, give its root in an environment variable.

```bash
SRF_DEFAULT_WS_ONNXRUNTIME_ROOT=<onnxruntime root> ./build.sh simulator
```

### 5. Check

On Linux the binaries are in `build/`. On macOS they are in `build-mac/` (`paths.sh`).

```bash
ldd build/srf_default_ws_simulator | grep onnxruntime
# libonnxruntime.so.1 => /home/<user>/opt/onnxruntime-gpu/1.26.0/lib/libonnxruntime.so.1

readelf -d build/srf_default_ws_simulator | grep -E 'RPATH|RUNPATH'
# RPATH .../onnxruntime-gpu/1.26.0/lib
```

Start the simulator and check the **RL Nav** tab in the web Viz (`viz/web/www/plugins/rl_nav.js`).

```bash
./run-simulator-vizweb.sh
```

On a working GPU, you see:

```text
provider  CUDAExecutionProvider
onnx      runtime 1.26.0
state     READY
```

On CPU fallback, `provider` shows `CPUExecutionProvider`.

## How the code handles it

### Provider choice and fallback

[engine/policy/onnx_policy.cpp](../engine/policy/onnx_policy.cpp)

Order of preference:

```text
CUDAExecutionProvider → CoreMLExecutionProvider → CPUExecutionProvider
```

- CUDA is a shared provider, so the string form `AppendExecutionProvider("CUDAExecutionProvider")` does not pick it up. The code calls `AppendExecutionProvider_CUDA(...)` explicitly.
- CUDA provider start-up needs `DefaultLogger`, so `Ort::Env` is created before any provider is added.
- If creating the session fails, the cause is kept in `provider_error_` and the session is created again on CPU.
- `provider_error` is included in the RL status string (`rl_nav_controller.cpp`).

### RL status and fallback

[engine/nodes/rl_nav/rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)

- If the policy file is missing or fails to load, a warning is logged. The fallback controller drives the robot instead. The fallback is set by the `fallback_controller` parameter. Its default is `rpp`.
- The status string includes `enable`, `fallback`, `policy`, `onnxruntime`, `provider`, `providers`, `provider_error`, `infer_ms`, `reason` and others.
- The `rl_nav_controller/reload` service reloads the policy.

### Web UI

[viz/web/www/plugins/rl_nav.js](../viz/web/www/plugins/rl_nav.js)

- The **RL Nav** panel shows provider, runtime, policy, fallback and model. The state is one of `ACTIVE`, `READY` or `OFF`.
- The Reload button calls `rl/reload`.
- The model list is read from `<artifacts>/<App name>/models/rl_nav_controller/<model name>/*.onnx`. If a folder has `policy.onnx`, that file is used first ([model_catalog.hpp](../engine/policy/model_catalog.hpp)).
- The default `models_directory` is `models/rl_nav_controller` under the `artifacts` directory when one is set. If not, it is the folder chosen at build time ([rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)).

### Build settings

- [CMakeLists.txt](../CMakeLists.txt)
  - `SRF_DEFAULT_WS_BUILD_RL_NAV` (default `ON`)
  - Finds the ONNX Runtime root and the `ONNXRUNTIME_INCLUDE_DIR` and `ONNXRUNTIME_LIBRARY` paths
  - When ONNX Runtime is found, builds with `SRF_DEFAULT_WS_HAS_ONNXRUNTIME=1`
  - Links with `-Wl,--disable-new-dtags` so the binary uses DT_RPATH. This makes the GPU library load before a CPU library in the system.
- [build.sh](../build.sh)
  - Uses `~/opt/onnxruntime-gpu/1.26.0` or `ONNXRUNTIME_ROOT`
  - Clears old include and library paths in the CMake cache with `-U`

## Examples

- Simulator:
  ```bash
  ./run-simulator-vizweb.sh
  # http://localhost:8080/ → RL Nav tab
  ```
- Real robot:
  ```bash
  ./run-real.sh
  ./run-viz-web.sh
  ```

## Troubleshooting

| Symptom | Check |
|---|---|
| `provider=CPUExecutionProvider` | The root folder is missing, or the runtime cannot find the provider |
| `provider_error=... DefaultLogger ...` | Was the CUDA provider added before `Ort::Env` was created? |
| `Failed to load ... libcublasLt.so.12` | The provider RPATH and the `cuda` symlinks |
| `libonnxruntime.so.1: version VERS_1.26.0 not found` | A CPU library in `/opt/ros` loads first. Check DT_RPATH and `--disable-new-dtags` |
| The first inference is slow | CUDA context and JIT start-up cost. Look at `infer_ms` from the second inference on |
