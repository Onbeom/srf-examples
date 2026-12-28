English · [한국어](README_KO.md)

# openarm — the two arms of OpenArm, in srf

An OpenArm (two arms of seven joints, each with a gripper) in srf, to look at and to move by hand: [in the simulator](#run-it-in-the-simulator), or one that runs on ROS 2. With ROS 2 nothing changes on the side of the arm: this app joins the running nodes through [ros2-bridge-srf](https://github.com/dooboostore-robotics/ros2-bridge-srf). Not run on the real arms yet (fake hardware only).

```mermaid
flowchart LR
  R["ROS 2: OpenArm<br/>robot_state_publisher ·<br/>joint_state_broadcaster"] -- "joint_states · tf · tf_static<br/>robot_description" --> B["bridge<br/>(srf App)"]
  B --> V["viz-web"]
  M["move"] -- "goals (commands: true)" --> B
  B -- "follow_joint_trajectory" --> R
```

## Run it in the simulator

No arm and no ROS nodes: the OpenArm v1.0 stands in the physics of [srf-simulator](https://github.com/dooboostore-robotics/srf-simulator), driven by [openarm-srf](https://github.com/dooboostore-robotics/openarm-srf). Its body is read from the `openarm_description` that is installed in ROS 2, so use a shell with `source <OpenArm workspace>/install/setup.bash`.

```bash
./run-simulator.sh   # PORT=9000. When the bridge has that port: PORT=9010, and SERVER=127.0.0.1:9010 for the viewer
./run-viz-web.sh     # http://localhost:8080/
./stop-simulator.sh
```

The viewer is the same as with ROS 2 ([Move the arms](#move-the-arms)). The simulator also takes the E-STOP: **E-PAUSE** and **E-STOP** are in the target menu at the top right, hold the lit button for 1 s to reset. After an E-STOP the arms fall.

- The motors have the gains of the maker's driver and no gravity compensation: the arms stand a few degrees under their target, and the hand a few centimeters.
- `configs/arms.yaml`: controllers, speed limits, tips. `configs/robots/openarm_v1.yaml`: motors. `configs/worlds/stand.yaml`: what stands around it.

## Run it with ROS 2

The launch file of the OpenArm has to be running. Both commands in the same kind of shell as that one (`source <OpenArm workspace>/install/setup.bash`).

| Command | What it does |
|---|---|
| `./run-bridge.sh` | The App that joins ROS 2. Where: `configs/ros2.yaml` (domain 99, on this computer) |
| `./run-viz-web.sh` | The viewer, http://localhost:8080/ |
| `./stop-bridge.sh` · `./stop-viz-web.sh` | Stop them |

The settings file decides the domain, not `ROS_DOMAIN_ID` of the shell: a value left in a shell never joins another robot.

## Good to know

- The OpenArm panel shows the joints of both arms between their limits, says when they stop coming, and moves them when commands are on. Its source is in `viz/web/front/`, built into `artifacts/viz/web/openarm.js`.
- It does not publish topics into ROS. Topics only come in.
- This robot has no `base_link`; its root is `world`. The fixed frame of the viewer, `map`, is put there.
- The meshes are not in this repository. The viewer reads them from `openarm_description` and `realsense2_description` as installed in ROS 2. The visual meshes (`.dae`) are large: the arms are complete a few seconds after the page opens.
- When the OpenArm is stopped and started again, nothing has to be connected again. While no `joint_states` come, the viewer shows `ros2` as an error in Diagnostics; the arms on the screen stay in their last pose.

## Move the arms

Only fake arms move: unless every `ros2_control` of `robot_description` is `mock_components/GenericSystem`, the bridge refuses all goals, and once it has seen another one it refuses until it is started again.

```bash
./run-bridge.sh --ros2 ros2_fake   # commands on, for the OpenArm that is running (domain 99)
./run-viz-web.sh
```

In the OpenArm panel of http://localhost:8080/ turn on **Move the arms** and drag a slider. The arm goes there at 0.5 rad/s (fingers 0.05 m/s). **Stop the arms** cancels every goal that went through this bridge. One page moves the arms at a time, the last one that turned it on. When the page is closed or dies, the arm stops within 0.5 s.

The **OpenArm** tab does the same by the hand: each arm has a handle at its TCP. Drag the ball to move it, an arrow to move it along one axis, a ring to turn it. The see-through arm shows where the joints would go, red = out of reach. Letting go moves nothing: [srf-manipulation](https://github.com/dooboostore-robotics/srf-manipulation) plans the trajectory there and the bar below shows it. The yellow line is the way of the TCP, and the see-through arm goes along it. The arm goes when you press **Execute** (with **Move the arms** on). **Path** is straight (a joint path when that does not work) or a joint path.

- The viewer plans: one planner node for each arm named under `tips` in `configs/arms.yaml`. The page finds the joints of the goal (`viz/web/front/ik.ts`).
- While the arm goes, the page keeps saying that it is there. After 0.5 s without that word the trajectory is canceled. Browsers slow down hidden tabs, so **the arm also stops when you switch to another tab**.
- Time until the arm stood still, measured on the fake arm: **Stop the arms** 0.02 s, page closed 0.5 s, viewer killed with `kill -9` 0.1 s.
- **Nothing checks collisions**, not with the other arm either.

Plain `./run-bridge.sh` only receives (`commands: false` in `configs/ros2.yaml`). With `commands: true` it opens one action for each controller, `<controller>/follow_joint_trajectory`, and passes goals, cancels and results on. From the command line:

```bash
./run-move.sh --controller left_joint_trajectory_controller --time 3 openarm_left_joint4=1.0
```

With commands on, the bridge does not start when it is joined to the network (`--bind` other than 127.0.0.1, or `network.servers`) and `network.security` is off: anyone could move the arms.

The other joints of the arm stay where they are. Ctrl-C stops the arm.

Before a goal goes to ROS the bridge looks at it (`engine/arm_guard`) and refuses it with the reason when

- the joints are not the ones of that controller, or a value is not a number,
- a joint goes outside its limits (URDF), or faster than `limits` (1 rad/s, gripper 0.1 m/s),
- it does not start from the pose the arm is in, or the arm has not reported its pose for a second.

It does **not** look for collisions: with the body, the table or the other arm.

| What happens | The arm |
|---|---|
| `run-move.sh` is stopped with Ctrl-C, killed, or its connection is cut | stops |
| The bridge is closed (Ctrl-C, `./stop-bridge.sh`) | stops, only what was sent from here; a goal of another program goes on |
| The bridge is killed (`kill -9`) or the computer hangs | **goes on to the end of its trajectory** |

A cut network without a closed connection is noticed only when the connection times out. This is not an emergency stop.

## Fake arms for tests

`tests/rig.launch.py` is the launch file of the OpenArm without RViz and MoveIt. It starts only in domain 77, and always with fake hardware.

```bash
ros2 launch tests/rig.launch.py
./run-bridge.sh --ros2 ros2_rig   # commands are on here
```

`./run-tests.sh` runs the tests of the guard. It needs no arms.
