# keyboard

The on-screen keyboard of DMOD: `libkeyboard` (layouts, layers, shift - the logic) and `keyboard` (the application that shows the keys
on a screen). The keys are posted as the events of a virtual keyboard to libinput, so every application gets them like the ones of
a hardware keyboard.

```
keyboard [--display NAME] [--node PATH] [--layout NAME]
```

- [Architecture](docs/architecture.md)
- [Layout files](docs/layout.md)
- [API of libkeyboard](docs/api-reference.md)

Layouts shipped: `en`, `pl` (`configs/keyboards/`). The one of the language of libinput is chosen when `--layout` is not given.

## Build and test

```bash
cmake -S . -B build -DDMOD_BUILD_TOOLS=ON && cmake --build build && (cd build && ctest --output-on-failure)
```
