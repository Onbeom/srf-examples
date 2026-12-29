# openarm-recycling

[한국어](README_KO.md)

A belt for sorting waste with two OpenArms that stand on opposite sides of it. At each robot one arm is for cans (yellow bin) and the other for PET bottles (blue bin). What the first robot misses is left for the second, and the rest falls into the grey bin at the end of the belt.

Now: the simulator of the belt with both robots, items that come at random, and a count of what ends where. **The arms only hold their pose, nothing is picked yet.** Simulation only.

| Folder | What |
|---|---|
| `simulator/` | the belt line: world, two robots, items, counting, pictures |
| `engine/planning/` | one arm in the world: IK, collision with belt and bins, where it reaches |
| `configs/` | `line.yaml` (items, bins, views), `worlds/line.yaml` (belt, stands, bins, robots), `objects/` (open bins) |
| `data-make/` | training pictures of the belt |
| `ml/` | training of the detector |

Items come in at one end of the 4 m belt. Robot 1 stands on one side, robot 2 is 1.9 m further on the other side, each between its yellow and its blue bin; seen from above, the bins of robot 2 are mirrored. They stand opposite because a hand cannot take what lies right at the rail of its own side: what robot 1 cannot reach there is on the far side of robot 2. `--layout one_side` puts both on one side.

Each robot is its own App and runs the nodes of [tests/openarm](../openarm) (controllers, limits, collision check, E-STOP), compiled from there.

## Build and run

The arm model v1.0 is not in this repository. `make-config.sh` takes its URDF and packages from where you have them and writes `artifacts/` (not in git): the packages, and a copy of the URDF.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
./make-config.sh --urdf arm.urdf --package openarm_description=DIR --package openarm_bimanual_moveit_config=DIR --package realsense2_description=DIR

# in real time until Ctrl-C, robots at ports 9000 and 9001
./build/simulator --config artifacts/app.yaml --world configs/worlds/line.yaml

# 300 s as fast as it goes, then the count and three pictures. No screen needed
./build/simulator --config artifacts/app.yaml --world configs/worlds/line.yaml --seed 1 --seconds 300 --pictures out

# where the hands reach on the belt, in numbers and drawn on it. --layout one_side: both robots on one side
./build/reach --config artifacts/app.yaml --world configs/worlds/line.yaml --pictures out

ctest --test-dir build -R item_counter
```

The items are the ones the detector learns from (`data-make/config/data.yaml`). The same seed gives the same items. Finished items stay counted, but only the newest 8 stay in the world (`feed.keep`): a pile in a bin makes the physics slower with each item.
