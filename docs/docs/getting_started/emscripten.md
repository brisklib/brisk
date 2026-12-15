# Experimental Emscripten build

Activate an Emscripten SDK and configure with the vcpkg toolchain and the community
`wasm32-emscripten` triplet. The SDK must provide the `emdawnwebgpu` port;
development uses Emscripten 7.0.5 with its pinned port v20261105.214757. For example, on Windows:

```powershell
. N:\emsdk\emsdk_env.ps1
cmake -S . -B build\Emscripten -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE=N:\vcpkg\scripts\buildsystems\vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=wasm32-emscripten `
  -DVCPKG_HOST_TRIPLET=x64-windows-static-md `
  -DBRISK_EXAMPLES=ON -DBRISK_TESTS=OFF -DBRISK_LTO=OFF
cmake --build build\Emscripten --target counter
```

Use a native vcpkg host triplet for the resource packer. The browser build uses
Asyncify and the SDK's `emdawnwebgpu` port instead of native Dawn and GLFW.
Serve the generated HTML and accompanying files over HTTP from a secure context
(such as localhost) in a WebGPU-enabled browser. Browser support is experimental:

- Only one canvas window is supported; native modal windows and file dialogs are unavailable.
- Clipboard reads and custom formats are unavailable, and text writes require browser permission or a user gesture.
- Unsupported platform operations emit warnings to the browser console.
- The virtual filesystem is not persistent by default; system fonts and dynamic libraries are unavailable.
- `async` runs on the main scheduler rather than a worker. Starting threads requires pthread support.
- HTTP(S) uses browser Fetch and is subject to CORS and browser security restrictions. Uploads are buffered,
  concurrent requests and disabling redirects are unsupported, and only browser-exposed headers are returned.
  Synchronous fetch suspends the application until it completes. Browser callbacks invoked while an Asyncify
  operation is suspended must not start another operation that suspends.
- Rendering falls back to grayscale text when dual-source blending is unavailable.

## Running the tests

Build the test binaries with `BRISK_TESTS=ON`, then run them in headless Chromium with WebGPU enabled:

```bash
cd scripts/emscripten
npm install
npx playwright install chromium
node run-tests.mjs ../../build/Emscripten-tests ../../build/Emscripten-tests/visualTest-emscripten
```

Failed visual tests are exported as PNG files to the output directory, one folder per suite.
The CI job `emscripten-ubuntu` in `.github/workflows/test.yml` runs the same steps on Ubuntu.