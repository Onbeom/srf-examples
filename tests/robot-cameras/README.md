English · [한국어](README_KO.md)

# robot-cameras

One robot in the simulator with two cameras: a RealSense on the wrist and a Pi camera at the front. The test runs 2 s and checks that color, depth and the front picture all arrive.

```bash
cmake -S tests -B tests/build && cmake --build tests/build --target robot_cameras && ctest --test-dir tests/build -R robot_cameras
```

The world and the robot are in `configs/`.
