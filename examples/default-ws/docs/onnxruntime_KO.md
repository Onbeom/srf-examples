[English](onnxruntime.md) · 한국어

# ONNX Runtime GPU / CPU (RL Nav)

RL 주행 제어기 ([rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)) 는 ONNX Runtime 으로 `policy.onnx` 를 추론한다.
GPU provider 가 있으면 CUDA 를 쓴다. 없거나 초기화에 실패하면 CPU 로 내려간다.

이 문서는 CUDA provider 를 설치하고 확인하는 방법, 실패할 때의 동작, 소스 위치를 정리한다.

## 기본 경로 (코드)

`build.sh` 와 `CMakeLists.txt` 는 ONNX Runtime 루트를 이 순서로 찾는다.

1. `SRF_DEFAULT_WS_ONNXRUNTIME_ROOT` (환경 변수)
2. `ONNXRUNTIME_ROOT` (환경 변수)
3. `~/opt/onnxruntime-gpu/1.26.0`

`build.sh` 는 루트 폴더가 있을 때만 CMake 에 넘긴다 (`build.sh:70-74`). 찾지 못하면 RL 은 CPU fallback 컨트롤러로만 동작한다 (`CMakeLists.txt`).

끄려면 `-DSRF_DEFAULT_WS_BUILD_RL_NAV=OFF` 로 빌드한다 (`CMakeLists.txt:56`).

## 설치 절차

아래는 Linux PC 에서 GPU 버전을 설치하는 절차다.

### 1. GPU용 ONNX Runtime 내려받기

NuGet GPU Linux 패키지를 쓴다. Python wheel 은 C++ header 가 없으므로 C++ 프로젝트에는 NuGet 패키지가 맞다.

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
└── cuda/          # CUDA 12.x / cuDNN 9 라이브러리 symlink
```

### 2. CUDA/cuDNN 라이브러리 연결

시스템 CUDA 가 있으면 그 경로를 써도 된다. 아래는 Isaac Sim 에 들어 있는 CUDA 12.8 / cuDNN 9 를 symlink 로 쓴 예다.

```bash
LDP=<Isaac Sim 설치 경로>/exts/isaacsim.pip.nv/pip_prebundle/nvidia
root=~/opt/onnxruntime-gpu/1.26.0
for d in cublas cudnn curand cufft cuda_runtime cuda_nvrtc cuda_cupti cuda_nvtx; do
  for f in "$LDP/$d/lib"/*.so*; do
    [ -e "$f" ] && ln -sf "$f" "$root/cuda/$(basename "$f")"
  done
done
# CUDA 12 runtime 이 다른 위치에 있으면 따로 연결한다
ln -sf <libcudart.so.12 경로> "$root/cuda/libcudart.so.12"
```

### 3. CUDA provider 라이브러리에 CUDA RPATH 넣기

`libonnxruntime.so` 가 provider 를 `dlopen` 할 때, provider 의 CUDA 의존성은 실행 파일의 RPATH 를 따라가지 않는다. provider 자체에 RPATH 를 넣어야 한다.

```bash
# patchelf 가 없으면 venv 에 설치
python3 -m venv /tmp/patchelf-venv
/tmp/patchelf-venv/bin/pip install patchelf

root=~/opt/onnxruntime-gpu/1.26.0
/tmp/patchelf-venv/bin/patchelf \
  --set-rpath '$ORIGIN/../cuda:$ORIGIN' \
  "$root/lib/libonnxruntime_providers_cuda.so"
```

### 4. 빌드

이 폴더에서 실행한다. 루트 폴더가 있으면 자동으로 잡힌다.

```bash
./build.sh simulator
./build.sh real
./build.sh tests
```

다른 ONNX Runtime 을 쓰려면 루트를 환경 변수로 준다.

```bash
SRF_DEFAULT_WS_ONNXRUNTIME_ROOT=<onnxruntime 루트> ./build.sh simulator
```

### 5. 검증

Linux 에서는 `build/`, macOS 에서는 `build-mac/` 아래 실행 파일을 본다 (`paths.sh`).

```bash
ldd build/srf_default_ws_simulator | grep onnxruntime
# libonnxruntime.so.1 => /home/<user>/opt/onnxruntime-gpu/1.26.0/lib/libonnxruntime.so.1

readelf -d build/srf_default_ws_simulator | grep -E 'RPATH|RUNPATH'
# RPATH .../onnxruntime-gpu/1.26.0/lib
```

시뮬레이터를 띄우고 웹 Viz 의 **RL Nav** 탭에서 확인한다 (`viz/web/www/plugins/rl_nav.js`).

```bash
./run-simulator-vizweb.sh
```

정상 GPU 라면:

```text
provider  CUDAExecutionProvider
onnx      runtime 1.26.0
state     READY
```

CPU fallback 이면 `provider` 가 `CPUExecutionProvider` 로 나온다.

## 코드에서의 처리

### Provider 선택과 fallback

[engine/policy/onnx_policy.cpp](../engine/policy/onnx_policy.cpp)

우선순위:

```text
CUDAExecutionProvider → CoreMLExecutionProvider → CPUExecutionProvider
```

- CUDA 는 shared provider 라서 문자열 `AppendExecutionProvider("CUDAExecutionProvider")` 로는 안 잡힌다. `AppendExecutionProvider_CUDA(...)` 를 명시적으로 부른다.
- CUDA provider 초기화가 `DefaultLogger` 를 쓰므로 `Ort::Env` 를 provider 추가보다 먼저 만든다.
- 세션 생성이 실패하면 `provider_error_` 에 원인을 남기고 CPU 로 다시 만든다.
- `provider_error` 는 RL 상태 문자열에 실린다 (`rl_nav_controller.cpp`).

### RL 상태와 fallback

[engine/nodes/rl_nav/rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)

- 정책 파일이 없거나 로드에 실패하면 경고를 남긴다. 주행은 fallback 컨트롤러가 맡는다. fallback 은 `fallback_controller` 파라미터로 정하고 기본값은 `rpp` 다.
- 상태 문자열에는 `enable`, `fallback`, `policy`, `onnxruntime`, `provider`, `providers`, `provider_error`, `infer_ms`, `reason` 등이 들어간다.
- `rl_nav_controller/reload` 서비스가 정책을 다시 읽는다.

### 웹 UI

[viz/web/www/plugins/rl_nav.js](../viz/web/www/plugins/rl_nav.js)

- **RL Nav** 패널에 provider, runtime, policy, fallback, model 을 보여준다. 상태는 `ACTIVE`, `READY`, `OFF` 중 하나다.
- Reload 버튼은 `rl/reload` 를 부른다.
- 모델 목록은 이 경로를 본다: `<artifacts>/<App 이름>/models/rl_nav_controller/<모델 이름>/*.onnx`. 같은 폴더에 `policy.onnx` 가 있으면 그것을 먼저 쓴다 ([model_catalog.hpp](../engine/policy/model_catalog.hpp)).
- 기본 `models_directory` 는 `artifacts` 설정이 있으면 그 아래 `models/rl_nav_controller` 다. 없으면 빌드 때 정한 폴더를 쓴다 ([rl_nav_controller.cpp](../engine/nodes/rl_nav/rl_nav_controller.cpp)).

### 빌드 설정

- [CMakeLists.txt](../CMakeLists.txt)
  - `SRF_DEFAULT_WS_BUILD_RL_NAV` (기본 `ON`)
  - ONNX Runtime 루트 자동 감지, `ONNXRUNTIME_INCLUDE_DIR`, `ONNXRUNTIME_LIBRARY` 탐색
  - ONNX Runtime 을 찾으면 `SRF_DEFAULT_WS_HAS_ONNXRUNTIME=1` 로 빌드한다
  - 링크 시 `-Wl,--disable-new-dtags` 를 써서 DT_RPATH 를 쓴다. 시스템의 CPU 라이브러리보다 GPU 라이브러리를 먼저 잡기 위해서다
- [build.sh](../build.sh)
  - `~/opt/onnxruntime-gpu/1.26.0` 또는 `ONNXRUNTIME_ROOT` 를 쓴다
  - CMake 캐시의 이전 include/library 경로는 `-U` 로 지운다

## 실제 예제

- 시뮬레이터:
  ```bash
  ./run-simulator-vizweb.sh
  # http://localhost:8080/ → RL Nav 탭
  ```
- 실기:
  ```bash
  ./run-real.sh
  ./run-viz-web.sh
  ```

## 문제 해결

| 증상 | 확인 |
|---|---|
| `provider=CPUExecutionProvider` | 루트 폴더가 없거나, 런타임이 provider 를 못 찾음 |
| `provider_error=... DefaultLogger ...` | `Ort::Env` 를 만들기 전에 CUDA provider 를 붙였는지 확인 |
| `Failed to load ... libcublasLt.so.12` | provider RPATH 와 `cuda` symlink 확인 |
| `libonnxruntime.so.1: version VERS_1.26.0 not found` | `/opt/ros` 의 CPU 라이브러리가 먼저 잡힘. DT_RPATH 와 `--disable-new-dtags` 확인 |
| 첫 추론이 느림 | CUDA context / JIT 초기화 비용. 두 번째 추론부터 `infer_ms` 를 본다 |
