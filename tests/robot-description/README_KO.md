[English](README.md) · 한국어

# robot-description

로봇 설명 (URDF · SRDF · 메시) 은 앱마다 통째로 복사해 둔다. 복사본끼리는 달라도 된다: 앱마다 제 로봇에 맞게 고친다. 이 시험은 복사본마다 제 폴더만으로 쓸 수 있는지 본다.

## 흐름

```mermaid
flowchart LR
    U["앱마다<br/>URDF"] --> M["package://<br/>메시"]
    Y["app.yaml<br/>packages"] --> M
    M --> F{"파일이<br/>있나"}
```

| 시험 | 보는 것 |
|---|---|
| 메시 | 앱마다 URDF 에 적힌 `package://` 메시가 그 앱의 app.yaml `packages` 로 풀리고 파일이 있나 |

```bash
cd tests && ./run.sh robot_description
```

실패하면 URDF 가 제 폴더에 없는 메시를 부르거나, app.yaml 에 그 패키지의 줄이 없는 것이다.
