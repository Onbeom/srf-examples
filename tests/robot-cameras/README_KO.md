[English](README.md) · 한국어

# robot-cameras

시뮬레이터의 로봇 하나에 카메라 둘을 단다: 손목의 RealSense 와 앞의 파이카메라. 2 초 동안 돌리고 색, 깊이, 앞 카메라의 그림이 모두 오는지 본다.

```bash
cmake -S tests -B tests/build && cmake --build tests/build --target robot_cameras && ctest --test-dir tests/build -R robot_cameras
```

월드와 로봇은 `configs/` 에 있다.
