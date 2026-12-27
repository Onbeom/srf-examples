English · [한국어](README_KO.md)

# robot-description

The robot description (URDF · SRDF · meshes) is copied whole into each app. The copies may differ: each app changes its own to fit its robot. This test checks that every copy stands on its own.

## Flow

```mermaid
flowchart LR
    U["URDF of<br/>each app"] --> M["package://<br/>meshes"]
    Y["app.yaml<br/>packages"] --> M
    M --> F{"do the files<br/>exist"}
```

| Test | What it checks |
|---|---|
| Meshes | Whether the `package://` meshes in the URDFs of the apps resolve through `packages` in that app's app.yaml and the files exist |

```bash
cd tests && ./run.sh robot_description
```

When it fails, the URDF names a mesh that is not in its own folder, or the app.yaml has no line for the package.
