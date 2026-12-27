English · [한국어](vlm_KO.md)

# VLM: SmolVLM2 image Q&A

> The VLM is for **question answering and description**. It is not part of the control loop.
> The LLM (Ollama) picks the intent. Only a `vlm_query` intent goes to `vlm/query`.

## 1. Sources

| File | Role |
|---|---|
| `engine/nodes/vlm/vlm_node.cpp` | Keeps the latest D435 frame, `vlm/query` service, `vlm/status` |
| `engine/nodes/llm_input/llm_input_node.cpp` | `vlm_query` → `vlm/query`, the answer goes to `llm/status` |
| `tools/vlm_server.py` | SmolVLM2-500M HTTP sidecar (`/query`) |
| `tools/ai-sidecars.sh` | Start and stop the sidecars on the PC |
| `viz/web/www/plugins/ai.js` | Shows the result in the AI panel |

## 2. Path

```text
"뭐 보여?" → LLM intent=vlm_query, question
  → llm_input: call_optional("vlm/query", {question})
    → vlm_node: latest camera/color/image_raw (rgb8 or jpeg)
      → POST http://127.0.0.1:8766/query
        {image_b64, encoding, width, height, question, context}
          → vlm_server: AutoProcessor + AutoModelForImageTextToText
            → answer
  → llm/status {tool: "vlm_query", answer}
```

- `vlm_node` keeps only the latest image from the camera callback. When a request comes in, it sends that one frame.
- `vlm/status` stages: `querying`, then `done` (with `answer`) or `error`.
- The service call waits during SmolVLM2 inference (1–3 s, an older measurement). It is called from the worker thread of `llm_input`.
- The default timeout is 60 s (`vlm_timeout`, `engine/engine.hpp`).
- The `llm_input` prompt tells the LLM to choose `vlm_query` only for questions about the camera or the scene. Weather, math, battery and robot status are not `vlm_query`.

## 3. Model

`context` holds the `robot_context` JSON as a string (TF, URDF size, lidar, camera, arm, wheels, battery). **The sidecar (`vlm_server.py`) does not read `context` today.** It uses only the question and the image.

```text
HuggingFaceTB/SmolVLM2-500M-Video-Instruct
revision 4cde9d208e19519c36917aa170fffc7e381aa0ad
```

- `vlm_server.py` loads `AutoProcessor` and `AutoModelForImageTextToText`.
- `do_image_splitting = False`, so one image is processed. `max_new_tokens = 96`, `do_sample = False`.
- Default device: MPS on a Mac if available, otherwise CPU. Override with `--device`.
  `ai-sidecars.sh` reads `SRF_DEFAULT_WS_VLM_DEVICE`, and its default is `cpu`.
- Model cache (`HF_HOME`): `artifacts/models/vlm/hf-cache`. There is no cache in this tree.

## 4. Running the sidecar

The robot (Pi) does not get torch or transformers. **Run the sidecar on the PC, and the robot connects to the PC's LAN IP.** If the Pi and the PC are separate, always use `--host 0.0.0.0`.

```bash
# Start the LLM/VLM/VLA sidecars together on the PC (the first run creates the venv)
tools/ai-sidecars.sh start

# Run only the VLM server directly (paths relative to the app)
tools/vla-venv/bin/python tools/vlm_server.py --host 0.0.0.0 --device cpu --threads 8
# ready http://0.0.0.0:8766/query
```

On the robot:

```bash
SRF_DEFAULT_WS_VLM_URL=http://10.2.150.129:8766/query ./build/srf_default_ws_real
```

The default is `http://127.0.0.1:8766/query` (`engine/engine.hpp`).

If the PC firewall (UFW) is on, open port 8766.

```bash
sudo ufw allow from 10.2.150.0/23 to any port 8766 proto tcp
```

Required packages: `torch`, `torchvision`, `transformers==5.10.4`, `num2words`, `pillow`.
`ai-sidecars.sh` checks that `torch`, `torchvision`, `transformers`, `num2words`, `PIL` and `numpy` can be imported in the venv. It installs only the missing `transformers==5.10.4` and `num2words`. `torch` and `torchvision` must already be there. Without `torchvision`, the SmolVLM image processor import can fail (an older symptom: `Unrecognized image processor`).

### Connection failures

| Symptom | Cause |
|---|---|
| `연결 실패: 127.0.0.1:8766` | The robot is looking at its own localhost → set `SRF_DEFAULT_WS_VLM_URL` to the PC's IP |
| 60 s timeout, no reply | The PC firewall blocks 8766, or the sidecar is bound only to `127.0.0.1` |
| `Unrecognized image processor` | `torchvision` is missing |
| The model keeps downloading | `artifacts/models/vlm/hf-cache` is empty. If `~/.cache/huggingface` exists, `ai-sidecars.sh` creates a link to it |

(I did not find the `연결 실패` text in the code. This row is from the older doc.)

## 5. Examples

```bash
# health check
curl -s http://127.0.0.1:8766/health
# {"ok": true, "model": "HuggingFaceTB/SmolVLM2-500M-Video-Instruct"}
```

In the web AI panel (the LLM picks `vlm_query`):

```text
"지금 카메라에 뭐가 보여?" → vlm_query
"앞에 뭐 있어?" → vlm_query
"뭐 보여?" → vlm_query
```

## 6. Limits

- It is a 500M model, so it is weak at fine object position and distance estimates. Measure distance with depth or lidar.
- The training setup and the SRF simulator differ in lighting and rendering, so a description can be wrong.
- Do not use VLM answers directly for control. Control is done by the LLM router with deterministic tools, or by the [VLA](vla.md).
