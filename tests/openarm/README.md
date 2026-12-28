English · [한국어](README_KO.md)

# openarm — the two arms of ROS 2, in srf

Shows an OpenArm (two arms of seven joints, each with a gripper) that runs on ROS 2 in srf. Nothing changes on the side of the arm: this app joins the running nodes through [ros2-bridge-srf](https://github.com/dooboostore-robotics/ros2-bridge-srf). Not run on the real arms yet (fake hardware only).

```mermaid
flowchart LR
  R["ROS 2: OpenArm<br/>robot_state_publisher ·<br/>joint_state_broadcaster"] -- "joint_states · tf · tf_static<br/>robot_description" --> B["bridge<br/>(srf App)"]
  B --> V["viz-web"]
```

## Run

The launch file of the OpenArm has to be running. Both commands in the same kind of shell as that one (`source <OpenArm workspace>/install/setup.bash`).

| Command | What it does |
|---|---|
| `./run-bridge.sh` | The App that joins ROS 2. Where: `configs/ros2.yaml` (domain 99, on this computer) |
| `./run-viz-web.sh` | The viewer, http://localhost:8080/ |
| `./stop-bridge.sh` · `./stop-viz-web.sh` | Stop them |

The settings file decides the domain, not `ROS_DOMAIN_ID` of the shell: a value left in a shell never joins another robot.

## Good to know

- The OpenArm panel shows the joints of both arms between their limits, and says when ROS 2 stops sending them. Its source is in `viz/web/front/`, built into `artifacts/viz/web/openarm.js`.
- It only receives. Its ROS node has no publishers, services or actions.
- This robot has no `base_link`; its root is `world`. The fixed frame of the viewer, `map`, is put there.
- The meshes are not in this repository. The viewer reads them from `openarm_description` and `realsense2_description` as installed in ROS 2. It cannot read the visual meshes (`.dae`) and draws the collision meshes (STL).
- When the OpenArm is stopped and started again, nothing has to be connected again.

## Fake arms for tests

`tests/rig.launch.py` is the launch file of the OpenArm without RViz and MoveIt. It starts only in domain 77, and always with fake hardware.

```bash
ros2 launch tests/rig.launch.py
./run-bridge.sh --ros2 ros2_rig
```
