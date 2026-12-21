# DUPLEX web interface

DUPLEX lets you scan text files, compare matches and step through the C++ algorithms. The interface uses React and TypeScript. The native server and the optional WebAssembly build both compile the code in [src/](../src/).

## Run locally

Install Node.js 22.12 or newer, npm and a C++17 compiler. The build uses `g++` by default. Set `CXX` to choose a different compiler. Run these commands from the repository root.

```sh
cd frontend
npm ci
npm run setup
npm start
```

Open [127.0.0.1:5173](http://127.0.0.1:5173). The first screen shows a saved run on 500 generated files. To run the engine yourself, choose **New scan → My files → Load 10 sample texts → Start scan**. With the default threshold of 5 bits, expect two exact groups and one near-duplicate group.

To scan a particular folder and try the fingerprint cache, stop the server and run the following command from `frontend/`.

```sh
npm start -- "/path/to/text-files"
```

Choose the local folder in **New scan** and scan it twice with caching enabled. The second scan can reuse SimHashes for unchanged files. The engine still performs the exact duplicate checks.

The server listens on the loopback address only. **My files** sends the selection to that local process, which deletes the temporary copies after the scan. The file picker accepts up to 25,000 files and 64 MiB in native mode. A folder passed on the command line stays in place. The server keeps generated samples and optional cache files in `.engine/`.

## Make a standalone demo

Install Emscripten and put `em++` on your PATH. We tested with Emscripten 4.0.12. After `npm ci`, run the following in `frontend/`.

```sh
npm run setup:offline
```

Open `dist/index.html` directly in a modern browser. This single file includes the interface, the WebAssembly engine and the saved demo runs. **My files** scans up to 4,000 text files and 16 MiB in a browser worker. The worker releases its in-memory files at the end of each scan. The repeat-scan demo replays a saved native run.

## Reproduce the optional simulation

With Python 3.10 or newer and either setup command completed, run the following from `frontend/`.

```sh
python3 simulation/build.py
npm run build
```

The **Simulation** tab compares the detected groups with known labels for sets of 500, 1,000, 2,000 and 4,000 synthetic texts. The alternative 2,000-file set changes the proportion of files in duplicate groups from 9% to 10%. With WebAssembly enabled, choose **New scan → Study** to rerun a set in the browser.

These synthetic examples are separate from the [course benchmarks](../results/). The script creates temporary datasets, runs native checks and saves the generated summaries and compressed texts locally. Timings depend on your machine.

## Development and tests

Run `npm run dev` after setup to work on the interface. After changing C++, rerun the relevant setup command. Regenerate the optional simulation if its inputs or algorithms changed.

| Command | What it checks |
|---|---|
| `npm run test:native` | Original C++ checks, file handling, cache reuse, baseline agreement and trace consistency |
| `npm test` | Native tests and the built interface. Includes WebAssembly tests when built and simulation comparisons when generated. |

The [C++ bridge](bridge/report.cpp) requests optional observations from [the pipeline](../src/pipeline.cpp) and serializes the results as JSON. The command-line finder leaves this tracing disabled. Git ignores dependencies, compiled output, cached fingerprints and generated runs.
