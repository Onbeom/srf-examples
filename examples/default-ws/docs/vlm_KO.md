[English](vlm.md) · 한국어

# VLM: SmolVLM2 이미지 질의응답

> VLM 은 **질의응답과 설명**용이다. 제어 루프에 넣지 않는다.
> LLM (Ollama) 이 intent 를 고르고, `vlm_query` 일 때만 `vlm/query` 로 간다.

## 1. 소스

| 파일 | 역할 |
|---|---|
| `engine/nodes/vlm/vlm_node.cpp` | 최신 D435 프레임 보관, `vlm/query` 서비스, `vlm/status` |
| `engine/nodes/llm_input/llm_input_node.cpp` | `vlm_query` → `vlm/query`, 답을 `llm/status` 로 |
| `tools/vlm_server.py` | SmolVLM2-500M HTTP sidecar (`/query`) |
| `tools/ai-sidecars.sh` | PC 에서 sidecar 시작/정지 |
| `viz/web/www/plugins/ai.js` | AI 패널에 결과 표시 |

## 2. 경로

```text
"뭐 보여?" → LLM intent=vlm_query, question
  → llm_input: call_optional("vlm/query", {question})
    → vlm_node: 최신 camera/color/image_raw (rgb8 또는 jpeg)
      → POST http://127.0.0.1:8766/query
        {image_b64, encoding, width, height, question, context}
          → vlm_server: AutoProcessor + AutoModelForImageTextToText
            → answer
  → llm/status {tool: "vlm_query", answer}
```

- `vlm_node` 는 카메라 콜백에서 최신 이미지만 들고 있다. 요청이 오면 그 한 장을 보낸다.
- `vlm/status` 단계: `querying` → `done` (`answer`) 또는 `error`.
- 서비스 호출은 SmolVLM2 추론 동안 (1–3 초, 예전 측정값) 기다린다. `llm_input` 의 워커 스레드에서 호출한다.
- 기본 timeout 은 60 초 (`vlm_timeout`, `engine/engine.hpp`).
- `llm_input` 의 프롬프트는 카메라나 장면을 묻는 질문에만 `vlm_query` 를 고르라고 한다. 날씨, 계산, 배터리, 로봇 상태는 `vlm_query` 가 아니다.

## 3. 모델

`context` 에는 `robot_context` JSON 이 문자열로 들어 있다 (TF, URDF 크기, 라이다, 카메라, 팔, 바퀴, 배터리). **지금 sidecar (`vlm_server.py`) 는 `context` 를 읽지 않는다.** 질문과 이미지만 쓴다.

```text
HuggingFaceTB/SmolVLM2-500M-Video-Instruct
revision 4cde9d208e19519c36917aa170fffc7e381aa0ad
```

- `vlm_server.py` 가 `AutoProcessor` 와 `AutoModelForImageTextToText` 를 로드한다.
- `do_image_splitting = False` 로 한 장만 본다. `max_new_tokens = 96`, `do_sample = False`.
- device 기본: Mac 에서 MPS 가 있으면 MPS, 없으면 CPU. `--device` 로 바꾼다.
  `ai-sidecars.sh` 는 `SRF_DEFAULT_WS_VLM_DEVICE` 를 쓰고 기본은 `cpu` 다.
- 모델 캐시 (`HF_HOME`): `artifacts/models/vlm/hf-cache`. 이 트리에는 캐시가 없다.

## 4. sidecar 실행

로봇 (Pi) 에는 torch/transformers 를 설치하지 않는다. **PC 에서 sidecar 를 띄우고 로봇이 PC 의 LAN IP 로 접속한다.** Pi 와 PC 가 나뉘어 있으면 반드시 `--host 0.0.0.0` 을 쓴다.

```bash
# PC 에서 LLM/VLM/VLA sidecar 를 한꺼번에 (처음에는 venv 를 만든다)
tools/ai-sidecars.sh start

# 하나만 직접 실행 (APP 기준 경로)
tools/vla-venv/bin/python tools/vlm_server.py --host 0.0.0.0 --device cpu --threads 8
# ready http://0.0.0.0:8766/query
```

로봇 쪽:

```bash
SRF_DEFAULT_WS_VLM_URL=http://10.2.150.129:8766/query ./build/srf_default_ws_real
```

기본값은 `http://127.0.0.1:8766/query` 이다 (`engine/engine.hpp`).

PC 방화벽 (UFW) 이 켜져 있으면 8766 을 연다.

```bash
sudo ufw allow from 10.2.150.0/23 to any port 8766 proto tcp
```

필요한 패키지: `torch`, `torchvision`, `transformers==5.10.4`, `num2words`, `pillow`.
`ai-sidecars.sh` 는 venv 에서 `torch`, `torchvision`, `transformers`, `num2words`, `PIL`, `numpy` 가 import 되는지만 보고, 빠진 것은 `transformers==5.10.4` 와 `num2words` 만 설치한다. `torch` 와 `torchvision` 은 미리 있어야 한다. `torchvision` 이 없으면 SmolVLM 의 image processor import 가 실패할 수 있다 (예전 증상: `Unrecognized image processor`).

### 연결 실패 확인

| 증상 | 원인 |
|---|---|
| `연결 실패: 127.0.0.1:8766` | 로봇이 자기 localhost 를 본다 → `SRF_DEFAULT_WS_VLM_URL` 에 PC IP 를 쓴다 |
| 응답 없이 60초 timeout | PC 방화벽이 8766 을 막았거나 sidecar 가 `127.0.0.1` 에만 붙었다 |
| `Unrecognized image processor` | `torchvision` 이 없다 |
| 모델을 계속 받는다 | `artifacts/models/vlm/hf-cache` 가 비어 있다. `ai-sidecars.sh` 가 `~/.cache/huggingface` 가 있으면 링크를 만든다 |

(위 메시지 중 `연결 실패` 는 코드에서 찾지 못했다. 예전 문서의 값이다.)

## 5. 예시

```bash
# 상태 확인
curl -s http://127.0.0.1:8766/health
# {"ok": true, "model": "HuggingFaceTB/SmolVLM2-500M-Video-Instruct"}
```

웹 AI 패널에서 (LLM 이 `vlm_query` 로 고른다):

```text
"지금 카메라에 뭐가 보여?" → vlm_query
"앞에 뭐 있어?" → vlm_query
"뭐 보여?" → vlm_query
```

## 6. 한계

- 500M 모델이라 세밀한 물체 위치와 거리 추정은 약하다. 거리는 depth 나 라이다로 따로 잰다.
- 학습 환경과 SRF 시뮬의 조명과 렌더가 달라서 설명이 틀릴 수 있다.
- VLM 답변을 제어에 직접 쓰지 않는다. 제어는 LLM 라우터와 결정적 도구, 또는 [VLA](vla_KO.md) 가 한다.
