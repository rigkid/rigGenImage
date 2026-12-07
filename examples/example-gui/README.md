# example-gui

Windowed GUI example for **rigGenImage**.

```bash
cmake -S packs/rigGenImage/examples/example-gui -B packs/rigGenImage/examples/example-gui/build
cmake --build packs/rigGenImage/examples/example-gui/build --target example-gui
./packs/rigGenImage/examples/example-gui/build/bin/example-gui
```

Stays open even when `HF_TOKEN` is unset, showing why the Hugging Face backend is unavailable
and disabling **Generate** until a backend can run. Provide `HF_TOKEN` either via the environment
(persists across restarts) or via the masked **Paste HF_TOKEN (session only)** input in the panel
(held in RAM only, never saved to `rigkit_settings.json`).

Pass `--smoke` to verify startup and panel creation and exit `0` without blocking.

