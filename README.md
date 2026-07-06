# dc_ws

Clean ROS 2 workspace for the Zing1 data collection edge agent.

## Layout

```text
.
├── src/
│   ├── edge_agent_core/
│   ├── edge_agent_msgs/
│   ├── edge_agent_transport_http/
│   └── ...
├── .gitattributes
├── .gitignore
└── README.md
```

The repository root is the ROS workspace root. Package source code, launch files,
message/service/action definitions, schemas, package scripts, and unit tests are
kept under `src/`.

## Build

On a machine with ROS 2 and colcon installed:

```bash
source /opt/ros/jazzy/setup.bash
colcon build --symlink-install
```

## Test

```bash
source install/setup.bash
colcon test
colcon test-result --verbose
```

## Publish Scope

This repository intentionally excludes local build outputs, board bring-up
scratch scripts, hardware probing utilities, logs, certificates, images,
archives, MCAP captures, local toolchains, and planning documents that are not
required to build the ROS workspace.
