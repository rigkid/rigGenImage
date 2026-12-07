# example-gui

Windowed GUI example for **rigGenImage**.

```bash
cmake -S packs/rigGenImage/examples/example-gui -B packs/rigGenImage/examples/example-gui/build
cmake --build packs/rigGenImage/examples/example-gui/build --target example-gui
./packs/rigGenImage/examples/example-gui/build/bin/example-gui
```

Stays open even when `HF_TOKEN` is unset, showing why the Hugging Face backend is unavailable
and disabling **Generate** until a backend can run. Set `HF_TOKEN` in the environment to generate
images and preview them in the window.

Pass `--smoke` to verify startup and panel creation and exit `0` without blocking.

