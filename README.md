# keyboard

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![CI](https://github.com/choco-technologies/keyboard/actions/workflows/ci.yml/badge.svg)](https://github.com/choco-technologies/keyboard/actions/workflows/ci.yml)

The on-screen keyboard of DMOD. The repository has two modules:

- `libkeyboard` - a DMOD library module: the layouts, the layers, shift (the logic),
- `keyboard` - a DMOD application module (`apps/keyboard`): the strip of keys on a screen.

## Description

`keyboard` shows a strip of keys (480 x 300) on a screen. What is touched is posted as the key events of a virtual keyboard
(`/dev/dmvinput0` of the `dmvinput` driver), so every application gets the keys like the ones of a hardware keyboard.
The layouts shipped are `en` and `pl` (`configs/keyboards/`); the one of the language of libinput is chosen when `--layout` is not given.

On a phone the strip is rented to `keyboard` by `phoneui` when an application asks for text (`libdmview_rent_request_text`).

## Building

### Using CMake

```bash
mkdir -p build
cd build
cmake ..
cmake --build .
```

CMake automatically uses an installed `dmod-dev` SDK. Without an SDK it fetches
dmod's `develop` branch from GitHub. With the SDK installed, a self-contained
module builds without a DMOD checkout or network access.

Pass `-DDMOD_DIR=/path/to/local/dmod` to select a local checkout, even when the
SDK is installed. The checkout needs its submodules: use `git clone --recursive`
or run `git submodule update --init --recursive` in an existing checkout.
To force the GitHub source build while an SDK is installed, pass
`-DDMOD_USE_INSTALLED_SDK=OFF`. Use separate build directories when switching
between source and installed SDK builds.

For an SDK in a custom prefix, pass `-DCMAKE_PREFIX_PATH=/path/to/prefix`.
Existing `DMOD_TOOLS_NAME` profiles also work with the SDK, for example
`-DDMOD_TOOLS_NAME=arch/armv7/cortex-m7` with the corresponding compiler
installed.

### Using Make

```bash
make DMOD_MODE=DMOD_MODULE DMOD_DIR=/path/to/dmod
```

The legacy Make integration uses a source checkout. For a `dmod-dev` installation,
use the CMake commands above.

## Testing

Tests are built automatically alongside the module (see `tests/`). Once built,
run them with `ctest`:

```bash
cd build
ctest --output-on-failure
```

`ctest` installs the test module's dependencies with `dmf-get` and then runs
it through `dmod_loader`. To run it manually instead:

```bash
export DMOD_DMF_DIR=$(pwd)/build/dmf
dmf-get install -d ${DMOD_DMF_DIR}/test_libkeyboard-local.dmd -y
dmod_loader build/dmf/test_libkeyboard.dmf
```

## Usage

The application is started by the launcher (it has an icon), or from a shell:

```
keyboard [--display NAME] [--node PATH] [--layout NAME] [<view>]
```

- `--display NAME` - the display (or the rent of the launcher) to take the strip on,
- `--node PATH` - the node of the virtual keyboard (default `/dev/dmvinput0`),
- `--layout NAME` - the layout (`en`, `pl`, ...).

An application of one's own can use the logic without the screen:

```c
#include "libkeyboard.h"
```

## API

| Function | Description |
|----------|-------------|
| `libkeyboard_create()` / `libkeyboard_create_for_node()` | Create an instance (posting the keys to a sink / to a node). |
| `libkeyboard_destroy()` | Destroy an instance. |
| `libkeyboard_load()` / `libkeyboard_load_named()` | Load a layout file / a layout by name. |
| `libkeyboard_press()` / `libkeyboard_release()` / `libkeyboard_tap()` | A key of the layout (a slot) is pressed, released, tapped. |
| `libkeyboard_label()`, `libkeyboard_layer_name()`, `libkeyboard_shift_locked()` | What the keys show now. |

See [include/libkeyboard.h](include/libkeyboard.h) for the full
declarations and [docs/api-reference.md](docs/api-reference.md) for the
complete reference.

## Documentation

See the `docs/` directory:

- **[architecture.md](docs/architecture.md)** - How the parts work together
- **[layout.md](docs/layout.md)** - The layout files
- **[api-reference.md](docs/api-reference.md)** - Complete API documentation

View documentation using `dmf-man libkeyboard`.

## Project Structure

```
keyboard/
├── apps/keyboard/     # The application: src/, icons/, screens/ (the page of the strip), scripts/gen_page.py
├── configs/keyboards/ # The layouts: en.ini, pl.ini
├── docs/              # Documentation (markdown format)
├── include/           # Public headers
│   └── libkeyboard.h
├── src/               # libkeyboard: engine.c, input.c, keys.c, layout.c, libkeyboard.c
├── tests/
│   ├── CMakeLists.txt
│   └── libkeyboard_test.c
├── CMakeLists.txt
├── Makefile
├── libkeyboard.dmr
└── manifest.dmm
```

## Author

Patryk Kubiak

## License

MIT
