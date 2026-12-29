"""이 과제의 값. 망 · 학습의 값과 까닭은 srf_gym.detect.cfg 에. 명령에서 이름=값 으로 바꾼다 (epochs=1 batch=8)."""
import sys
from dataclasses import dataclass, field
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path += [str(HERE.parents[3] / "libs/srf-gym"), str(HERE.parents[2] / "rl_recycling/object-detector-server")]  # 뒤의 것: 서버와 같은 풀기 (detector.py)
from srf_gym.detect.cfg import DetectorCfg  # noqa: E402


@dataclass
class BeltDetectorCfg(DetectorCfg):
    name: str = "belt_v1"
    data: str = str(HERE.parents[1] / "data-make/out/v1")
    classes: list = field(default_factory=lambda: ["can", "pet", "other"])  # other = 집지 않는 것. 찌그러짐은 종류가 아니다 (정답의 칸으로만 남는다)
    val: int = 2000
