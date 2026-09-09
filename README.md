![QBox logo](qbox.png)

# QBox

QBox is a SystemC/QEMU co-simulation framework for virtual-platform development. It integrates QEMU into SystemC through TLM-2.0 and combines processor and device models with SystemC components. Supported processor families include ARM, RISC-V, and Hexagon.

**Featured:** [Qualcomm Dragonwing™ Virtual Platform](platforms/dragonwing/README.md) · [Competition](docs/competition/COMPETITION_SPLASH.md)

## Documentation

Browse the [documentation hub](docs/README.md) for build, platform, configuration, component, library, monitor and debugging, networking, Python, plugin, and competition guides.

## Quick start

For the Ubuntu 22.04/24.04 CI-configured preset recipe, install dependencies, then configure, build, and test:

```bash
sudo scripts/install_dependencies.sh
cmake --preset gcc -DLIBQEMU_TARGETS="aarch64;hexagon"
cmake --build --preset gcc --parallel
ctest --preset gcc
```

These commands match the CI configuration. GitHub Actions is currently disabled, so this recipe has not been run in CI. Preset commands require CMake 3.21 or newer.

## Architecture

Guest software runs on the modeled platform. QBox connects QEMU CPU/device models to SystemC TLM-2.0 models. Lua and CCI configure the components, parameters, and connections.

![QBox architecture overview](qbox_arch.png)

QEMU can use TCG or host-specific acceleration, depending on the build and host. The diagram is a high-level overview, not a tested support matrix; see the [build guides](docs/building.md) and [platform guides](docs/README.md) for configuration requirements.

## Building

See the [Building QBox guide](docs/building.md) for platform prerequisites, support status, and configure, build, test, and install instructions.

### Selecting Tests

`QBOX_CORE_TEST_DIRS` is a semicolon-separated list relative to `tests/`.
It defaults to `components;sync;utils;qbox`; only selected suites are
configured and built by `qbox_core_unit_tests`. CPU tests are further
selected by `QBOX_CPU_TEST_ARCHS` (default `aarch64;hexagon;riscv32`).

For broad component coverage and AArch64 CPU tests only:

```bash
cmake --preset gcc -DBUILD_TESTING=ON \
  -DQBOX_CORE_TEST_DIRS="components;sync;utils;qbox" \
  -DQBOX_CPU_TEST_ARCHS=aarch64 \
  -DQBOX_CPU_TEST_SYNC_POLICY_COMBINATION=multithread-freerunning \
  -DQBOX_CPU_TEST_NUM_CPU_COMBINATION="1;2;4" \
  -DQBOX_ENABLE_MCIPS_TESTS=OFF
cmake --build --preset gcc --target qbox_core_unit_tests
ctest --preset gcc --output-on-failure
```

The CPU matrix axes are cache lists. Without overrides, their original
multi-policy, 1/2/4/32-CPU and MCIPS settings remain in effect. Individually
registered regression tests retain their own parameters. To run fewer
configured tests, use CTest `-R <regex>`; it does not change compilation.
Existing host/feature guards still apply. Apollo's Yocto recipe uses the
bounded AArch64 profile above and runs its platform tests separately.


## C++ Standard

QBox requires C++17 and is compatible with SystemC versions from
SystemC 2.3.1a.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

See [LICENSE](LICENSE).
