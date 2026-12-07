# example-genimage

Headless smoke / CLI for **rigGenImage**.

```bash
cmake -S packs/rigGenImage/examples/genimage -B packs/rigGenImage/examples/genimage/build
cmake --build packs/rigGenImage/examples/genimage/build --target example-genimage
./packs/rigGenImage/examples/genimage/build/bin/example-genimage --smoke
```

`--smoke` exits 0 when `HF_TOKEN` is unset (CI / offline). With a token it runs a
live generation. Optional `--prompt` and `--out path.png`.
