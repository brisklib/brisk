// Runs the Emscripten test binaries in headless Chromium (WebGPU enabled) and collects failed visual-test images.
// Usage: node run-tests.mjs <build-dir> [output-dir]
import { copyFile, mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { createServer } from "node:http";
import { dirname, extname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { chromium } from "playwright";

const here = dirname(fileURLToPath(import.meta.url));
const buildDir = process.argv[2];
const outDir = process.argv[3] ?? join(buildDir, "visualTest-emscripten");
if (!buildDir) {
    console.error("usage: node run-tests.mjs <build-dir> [output-dir]");
    process.exit(2);
}

// The tests write failed visual images to PROJECT_BINARY_DIR/visualTest inside the virtual filesystem.
// That path is the absolute build directory as CMake sees it, so pass the same directory here.
const virtualVisualDir = resolve(buildDir, "visualTest").replace(/\\/g, "/");

const suites = ["core_tests", "network_tests", "window_tests", "gui_tests", "widgets_tests", "graphics_tests"];
const mimeTypes = { ".html": "text/html", ".js": "text/javascript", ".wasm": "application/wasm", ".png": "image/png" };
const timeoutMs = 15 * 60 * 1000;

await rm(outDir, { recursive: true, force: true });
await copyFile(join(here, "runner.html"), join(buildDir, "runner.html"));

const server = createServer(async (req, res) => {
    try {
        const path = decodeURIComponent(new URL(req.url, "http://localhost").pathname);
        const body = await readFile(join(buildDir, path));
        res.writeHead(200, { "Content-Type": mimeTypes[extname(path)] ?? "application/octet-stream" });
        res.end(body);
    } catch {
        res.writeHead(404);
        res.end();
    }
});
await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
const baseUrl = `http://127.0.0.1:${server.address().port}`;

const browser = await chromium.launch({
    headless: true,
    args: [
        "--enable-unsafe-webgpu",
        "--enable-features=Vulkan",
        "--use-vulkan=swiftshader",
        "--enable-unsafe-swiftshader",
        "--use-angle=swiftshader",
        "--ignore-gpu-blocklist",
    ],
});

let failed = false;
const page = await browser.newPage();
page.on("pageerror", (err) => console.error(`[pageerror] ${err.message}`));

for (const suite of suites) {
    console.log(`=== ${suite}`);
    await page.goto(`${baseUrl}/runner.html?test=${suite}`);
    // Catch2 prints a summary when the run finishes; the Emscripten exit hook is not reliably called on success.
    await page.waitForFunction(
        () => window.testStatus.done || /test cases:|All tests passed/.test(document.getElementById("harness-output").textContent),
        null,
        { timeout: timeoutMs, polling: 1000 },
    );
    const status = await page.evaluate(() => window.testStatus);
    const output = (await page.evaluate(() => document.getElementById("harness-output").textContent)).replace(
        /\x1b\[[0-9;]*m/g,
        "",
    );
    const summary = output.split("\n").filter((l) => /test cases:|assertions:|All tests passed/.test(l));
    console.log(summary.join("\n"));
    const suiteFailed = summary.some((l) => /failed/.test(l)) || (status.done && status.exit !== null && status.exit !== 0);
    if (summary.length === 0 || suiteFailed) {
        console.error(`${suite} failed (exit=${status.exit})`);
        failed = true;
    }

    // Failed visual tests are written to the in-memory virtual filesystem; export them for artifacts.
    const images = await page.evaluate((dir) => {
        const toBase64 = (bytes) => {
            let binary = "";
            for (let i = 0; i < bytes.length; i += 0x8000) {
                binary += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
            }
            return btoa(binary);
        };
        try {
            return FS.readdir(dir)
                .filter((f) => f.endsWith(".png"))
                .map((f) => ({ name: f, data: toBase64(FS.readFile(`${dir}/${f}`)) }));
        } catch {
            return [];
        }
    }, virtualVisualDir);
    if (images.length > 0) {
        const suiteDir = join(outDir, suite);
        await mkdir(suiteDir, { recursive: true });
        for (const image of images) {
            await writeFile(join(suiteDir, image.name), Buffer.from(image.data, "base64"));
        }
        console.log(`exported ${images.length} failed visual test image(s) to ${suiteDir}`);
    }
}

await browser.close();
server.close();
process.exit(failed ? 1 : 0);
