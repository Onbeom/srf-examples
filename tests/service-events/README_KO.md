[English](README.md) · 한국어

# service-events

서비스에 무엇을 물었는지 누가 봐도 되나? 이 저장소의 모든 서비스와 액션은 `configs/services.json` 에 있다: `shown` (물음과 답이 `<서비스>/_service_event` 에 보여도 된다) 또는 `withheld` (누가 언제 불렀는지만: 비밀번호, 열쇠, 친 글자). 서비스를 더하거나 옮기거나 지우면 그 줄도 고친다.

```bash
python3 tests/service-events/tests/check.py          # 목록과 코드가 다르면 실패한다
python3 tests/service-events/tests/check.py --list   # 아직 목록에 없는 것
```
