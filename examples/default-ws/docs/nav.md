English · [한국어](nav_KO.md)

# Navigation behaviors: drive/turn, wall approach, hide

Driving has three parts.

- **drive/turn**: measures distance and angle with odom.
- **approach**: drives up to a wall in front, using the lidar.
- **hide**: moves behind a wall, using the costmap and nav2.

"Forward 1 m" is odom control, not nav2.

## 1. Sources

| File | Role |
|---|---|
| [llm_input_node.cpp](../engine/nodes/llm_input/llm_input_node.cpp) | runs drive/turn, publishes `cmd_vel_nav` |
| [nav_behavior_node.cpp](../engine/nodes/nav_behavior/nav_behavior_node.cpp) | `nav/hide`, `nav/approach`, `nav/stop`, `nav/status` |
| [command_rules.cpp](../engine/nodes/llm_input/command_rules.cpp) | rules that turn a sentence into a drive action |
| [engine.cpp](../engine/engine.cpp) | builds twist_mux → velocity_smoother → collision_monitor |
| [srf-nav](../../../libs/srf-nav/README.md) | planner, controller, bt_navigator, and costmap nodes |
| [costmap_node.hpp](../../../libs/srf-nav/include/srf_nav/nodes/costmap_node.hpp) | global and local costmap |

## 2. drive / turn

```text
"앞으로 1m"   (the user says "forward 1 m")
  → command_rules: {"intent":"drive","direction":"forward","meters":1.0}
  → start_drive
    save the odom start point
    cmd_vel_nav linear 0.15 m/s (drive_speed_)
    hypot(odom - start) >= 1.0 → stop
  → llm/status done {distance: 1.01}
```

- `start_drive(id, meters, sign)`: sign +1 is forward, -1 is backward. The distance is clamped to 0.05 to 5.0 m.
- `start_turn(id, "left" | "right", degrees)`: angular speed ±0.8 rad/s. Done when the odom yaw reaches the target.
- If the distance grows less than 1 cm, or the angle less than 0.02 rad, for 2 seconds, it fails with `drive stalled (collision?)` or `turn stalled (collision?)`.
- The time limit is 30 seconds.
- Default values in the sentence rules: a turn with no angle is 90°. A drive with no distance is 0.5 m.
- A drive from the LLM path with no `meters` fails with `drive에 meters가 없다`.

Topic chain:

```text
cmd_vel_nav → twist_mux (priority 10) → velocity_smoother → collision_monitor → cmd_vel
```

Teleop (`cmd_vel_teleop`) has priority 100.
The collision monitor can stop the robot first, using the costmap and scan.

### Examples

These are examples of sentences and their parsed results. The full list is in [commands.md](commands.md).

| Command | Result |
|---|---|
| `앞으로 1m` | forward 1.0 |
| `전진 1미터` | forward 1.0 |
| `앞으로 가` | forward 0.5 |
| `직진` | forward 0.5 |
| `1m 앞으로` | forward 1.0 |
| `go forward 1 meter` | forward 1.0 |
| `move forward 50cm` | forward 0.5 |
| `앞으로 0.5m 이동` | forward 0.5 |
| `전진해` | forward 0.5 |
| `뒤로 0.5m` | backward 0.5 |
| `후진` | backward 0.5 |
| `뒤로 가` | backward 0.5 |
| `back up 30cm` | backward 0.3 |
| `왼쪽으로 90도` | left 90° |
| `좌회전` | left 90° |
| `오른쪽으로 45도` | right 45° |
| `우회전` | right 90° |
| `turn left 90` | left 90° |
| `turn right` | right 90° |
| `멈춰` | stop |

## 3. Wall approach (approach, lidar)

`"앞에 보이는 벽까지 가까이 붙어"` ("get close to the wall in front") → `nav/approach`.

```cpp
// nav_behavior_node.cpp
constexpr double kStopDistance = 0.28;  // margin: the collision monitor can stop the robot first
constexpr double kCloseEnough = 0.35;   // if it stalls this close to the wall, it counts as success

// front = the smallest range within ±0.35 rad in front, from scan
// front <= 0.28 → stop, success
// stalled for 3 s and front <= 0.35 → success (the collision monitor stopped it first)
// stalled for 3 s and front > 0.35 → fail (approach stalled)
// 20 s time limit → fail (approach timeout)
```

- It reads only the front beams of the `scan` topic. No map is needed.
- Because of the chassis and the collision monitor, the robot really stops 0.2 to 0.3 m from the wall.
- If there is no wall within ±0.35 rad in front, it fails at once with `전방 0.35rad 안에 벽/물체가 없다`.

### Example

```text
"앞에 보이는 벽까지 가까이 붙어"
  → nav/approach accepted
  → nav/status approaching {front: 0.42}
  → nav/status approaching {front: 0.31}
  → nav/status done
```

## 4. Hide (behind a wall)

`"안 보이는 곳으로 숨어"` ("hide where you cannot be seen") → `nav/hide`.

```cpp
// 1. current pose: frame → base_link TF (lookup waits up to 0.5 s)
// 2. free-cell candidates in the global costmap: cost < 50, distance 1.0 to 4.5 m
// 3. line_of_sight_blocked(): hidden if the ray to the candidate crosses cost >= 65 (wall or inflation)
// 4. send the hidden free cell as a NavigateToPose goal
```

- Without a costmap, it refuses with `costmap이 없다 (지도/SLAM 필요)`. Load a map or run SLAM first.
- nav2's planner and controller avoid collisions, using the costmap and scan.
- The goal is a free cell, not a cell inside the wall. It is a place that is out of sight, not a place touching the wall.
- `nav/status` sends `navigating` (with `remaining`), then `done` or `error`.
- It waits 90 seconds for the nav2 result. If the goal is not reached by then, it fails.
- If the map does not match the real world, it may replan again and again. Cancel with `정지` (`nav/stop`) in that case.

### Example

```text
"안 보이는 곳으로 숨어"
  → nav/hide accepted
  → nav/status navigating {goal: [...], remaining: 3.2}
  → nav/status navigating {remaining: 1.1}
  → nav/status done
```

## 5. Map and pose estimate

- Load maps and start SLAM from the Viz.
- The pose estimate state is logged as `slam: mode=<mode> ... localized=<yes|no>`. The mode is `mapping` or `idle` (`engine.cpp`).
- The nav2 global costmap topic is `global_costmap/costmap` (OccupancyGrid, latched).

Without a map, hide fails. Approach and close pick work without a map.

## 6. Debugging

| Symptom | Check |
|---|---|
| drive does not move | `drive stalled` in `llm/status`, collision_monitor output, `cmd_vel` |
| turn does not turn | odom yaw, `turn stalled`, collision_monitor |
| approach fails at once | `전방 0.35rad 안에 벽/물체가 없다`. Turn the robot toward a wall |
| approach stalls | the `front` value, and the 0.28 and 0.35 thresholds |
| hide is refused | `costmap이 없다`. Check the map load or SLAM |
| hide keeps navigating | the `remaining` value, nav2 replanning, whether the map matches the real position |
| hide cancelled | `정지` in the AI panel → `nav/stop` |

## 7. Limits

- Hide is sensitive to map quality. If the map is old or the pose estimate is wrong, the "hidden free cell" may not really be behind a wall.
- Approach uses only the lidar. It cannot see glass, low steps, or holes.
- Drive and turn use odom. If the wheels slip, the distance and angle are wrong.
