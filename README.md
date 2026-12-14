# srf-examples

Complete robot applications built on [srf](https://github.com/dooboostore-robotics/srf), the ROS 2–style C++ robotics framework. Each example is a workspace you can build and run: on the real robot (Raspberry Pi) and in the simulator on a PC, with the same code.

| Example | What it is |
|---|---|
| [recycling-ws](recycling-ws/README.md) | Recycling-sorting robot: a TurtleBot3 Manipulation (Waffle Pi + OpenMANIPULATOR-X) with a wrist RealSense D435 finds cans, PET bottles and paper cartons in a maze, picks them up and drops each into the right bin. Mission skills, object detection, web viewer, MuJoCo simulator, ML tooling. |
| [default-ws](default-ws/README.md) | Base TurtleBot3 workspace: OpenCR + LDS-03 on the Pi, SLAM, navigation, arm control, Qt and web viewers. A starting point for your own robot. |

## Layout

```
libs/                     the libraries and tools these examples use, as git submodules
  srf/                    the srf command (topic · service · bag), srf::bag recording, and the family's docs
  srf-engine/             the core library: nodes, topics, TF, actions, control, SLAM, maps
  srf-nav/                navigation: Nav2-style stack, navigator, velocity smoother, collision monitor
  srf-manipulation/       arm: MoveIt-style planning, arm servo, URDF arm chain
  srf-viz/                viewers: Qt (3D/2D), web, terminal
  srf-simulator/          MuJoCo-based simulator core and truth view
  opencr-srf/             ROBOTIS OpenCR driver (wheels, arm, IMU) + board firmware
  lds03-srf/              ROBOTIS LDS-03 lidar driver
  realsense-srf/          Intel RealSense D400 camera driver
  data-studio/            robot learning data: detection labels (the labeler); imitation-learning episodes next
recycling-ws/             example: recycling-sorting robot
default-ws/               example: base TurtleBot3 workspace
```

Not a submodule: the [ROS 2 bridge](https://github.com/dooboostore-robotics/ros2-bridge-srf) — the examples don't need it. To build an example with `-D<APP>_WITH_ROS2=ON`, clone it next to srf-examples (`../ros2-bridge-srf`).

The examples find the libraries at `../libs/<name>`; each library also builds on its own (see its README).

## Getting started

System packages once (C++20 compiler, CMake ≥ 3.25, Qt6 for the simulator window; MuJoCo and the srf libraries come with the repo):

```bash
brew install cmake qt jpeg-turbo                                     # macOS
sudo apt install -y build-essential cmake pkg-config git qt6-base-dev libgl1-mesa-dev libjpeg-dev   # Ubuntu 24.04
```

Then one line — clone with the libraries, build, test, and start the robot in the simulator with the web viewer:

```bash
git clone --recursive https://github.com/dooboostore-robotics/srf-examples.git && cd srf-examples/recycling-ws && ./build.sh && ./run-tests.sh && ./run-simulator-vizweb.sh   # → http://localhost:8080
```

`./build.sh` builds the robot engine, the simulator and the web viewer on a PC (only the robot engine on a Pi). Already cloned without `--recursive`? `git submodule update --init`.

Requirements and the full setup (Python environments, models, AI servers, deploying to the robot) are in each example's docs, e.g. [recycling-ws/documents/setup.md](recycling-ws/documents/setup.md).

## Updating the libraries

The submodules are pinned to the commits these examples were tested with. To move to the latest:

```bash
git submodule update --remote libs/srf     # or any other libs/<name>
```
