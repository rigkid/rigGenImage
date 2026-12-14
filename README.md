# rigGenImage

Image-generation trunk for RigKit hosts. `GenImageService` runs one job at a time on a worker
thread (submit, poll, cancel), writes a PNG + JSON sidecar under the app user-data `genimage/`
folder, and hands the file to the host (e.g. `PixelDoc::placeOverlayImage`). An engine is an
`IGenImageBackend` registered on the service; the pack ships one, the Hugging Face cloud backend.
Local engines are leaf packs (**rigStableDiffusion**) that register their own backend from
`setup()`.

No Dear ImGui here. Chrome lives in the app (the PixelPlotter Generate panel).

`SGenImageTrigger` (Update) watches `CGenImageJob` from **rigGenImageComponent**: rising-edge
`trigger`, `cooldownSec`, single-flight queue through `GenImageService`. Hosts call
`setSourceProvider` to supply img2img PNG bytes (buffers stay off the POD) and
`setDoneHandler` to apply results (texture swap, mutation count).

## Backends

| Id | Where | Needs |
|----|-------|-------|
| `hf` | this pack | `HF_TOKEN` env, libcurl (cloud, cost per image) |
| `stable-diffusion` | **rigStableDiffusion** | prebuilt `sd-cli` + a model in the shared store |

Automatic pick (`prefs().backend` empty): the first **available local** backend, then an
available cloud backend, then the first registered one so its unavailable reason shows. A token
in the environment never makes the cloud the default over a working local engine.

Every backend answers `GenImageBackendStatus`: `available`, `actualBackend` (`cloud-https`,
`vulkan`, `cuda`, `metal`, `cpu`, `unavailable`), `actualDevice`, `unavailableReason`. The sidecar
JSON records the backend that really ran and the seed it used.

## Request

`GenImageRequest` is a plain struct (not ECS): prompt, `negativePrompt`, `model` (empty = backend
default), size, `steps`, `cfgScale` (`<= 0` = default), `seed` (`-1` = engine picks), `mode`,
`strength`, `sourcePng`, `maskPng`, optional `backendId`. Engine-only knobs live in the backend's
prefs.

| Mode | Hugging Face default model |
|------|-----------------------------|
| Text to image | `black-forest-labs/FLUX.1-schnell` |
| Image to image | `black-forest-labs/FLUX.1-Kontext-dev` |
| Inpaint | `black-forest-labs/FLUX.1-Fill-dev` |

```cpp
auto& svc = packs->getPack<rigkit::rigGenImage>()->service();
rigkit::GenImageRequest req;
req.prompt = "a red cube on a table";
if (!svc.submit(std::move(req))) {
	spdlog::warn("{}", svc.statusText()); // why: no token, no model, unsupported mode ...
}
// each Update:
rigkit::GenImageResult done;
if (svc.poll(done) && done.ok) {
	// done.pngPath, done.actualBackend, done.seed
}
```

## Hugging Face backend

Provider availability varies - a rejected model surfaces the HTTP error, never a silent no-op.

**Token:** set `HF_TOKEN` in the environment, or pass a RAM-only token for the current process
via `HfImageBackend::setSessionToken(...)` (exposed in `examples/example-gui`). Never stored in
prefs (`rigkit_settings.json`), `.rig`, or logs. Create a token with Inference Providers
permission at [huggingface.co/settings/tokens](https://huggingface.co/settings/tokens).

**Cost:** about $0.003 per image for FLUX.1-schnell (provider pass-through); edit/fill models
cost more.

**Pi:** libcurl is optional. Without it the pack builds and `hf` reports unavailable. With it
you need `libcurl4` at runtime and `libcurl4-openssl-dev` to build. Generation is network-bound
and off the frame loop. Keep this pack off lean installs that omit curl.

## Build the examples

Headless CLI / smoke (`examples/genimage`):

```bash
cmake -S packs/rigGenImage/examples/genimage -B packs/rigGenImage/examples/genimage/build
cmake --build packs/rigGenImage/examples/genimage/build --target example-genimage
# Offline smoke (no backend available = exit 0 skip):
./packs/rigGenImage/examples/genimage/build/bin/example-genimage --smoke
# Live (needs HF_TOKEN):
HF_TOKEN=hf_... ./packs/rigGenImage/examples/genimage/build/bin/example-genimage \
  --prompt "a red cube on a table" --out /tmp/cube.png
```

Windowed GUI (`examples/example-gui` — stays open even when `HF_TOKEN` is unset):

```bash
cmake -S packs/rigGenImage/examples/example-gui -B packs/rigGenImage/examples/example-gui/build
cmake --build packs/rigGenImage/examples/example-gui/build --target example-gui
./packs/rigGenImage/examples/example-gui/build/bin/example-gui
```

## Agent hosts

`GenImageService` is the one owner. `example-pixelEditor` registers a Colibri `generate_image`
tool (`needsConfirm`, optional `mode` / `strength` / `backend`) that submits the same service.
Midjourney is not supported (no public API).

[API/docs](https://rigkid.github.io/rigGenImage/)
