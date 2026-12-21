# Testing AbiWord

AbiWord 3.1 uses **Meson / Ninja** (`meson test`) for all unit, integration,
UI smoke, fuzzing, and CLI benchmark suites across Linux (GTK 4), macOS
(Cocoa), and Windows (Win32).

## Unit and regression test suites

Configure with `-Dtests=true` (enabled by default), build, and run all suites:

```sh
meson setup build -Dtests=true
meson compile -C build
meson test -C build --print-errorlogs
```

Registered targets include:

- **`AbiWord-test`** — Core XP + platform suites (`src/af/`, `src/text/ptbl/`,
  `src/text/fmt/`, `src/wp/ap/` including `ap_Recovery`, `src/wp/impexp/`
  including `ie_formats.t.cpp`, `ie_imp_memory.t.cpp`, `ie_Table.t.cpp`).
- **`test_llm`** — Unit tests for the LLM plugin (`plugins/llm/xp/t/test_LLM.cpp`).
- **`test_collab`** — Unit tests for TCP collaboration packets and session logic
  (`plugins/collab/core/t/test_Collab.cpp`).
- **`wv-hardening`**, **`wv-sprm`**, **`wv-ole`** — Security and format tests
  for the in-tree `third_party/wv` Word 97–2003 library.

Individual suites inside `AbiWord-test` can be filtered with `-E`:

```sh
./build/src/AbiWord-test -E core.wp.impexp.table
```

## GTK 4 UI smoke test (Linux)

`abiword-ui-smoke` (`src/wp/test/unix/ui_smoke_gtk4.cpp`) opens a rich document
(styles, table, embedded PNG) and exercises 12 GTK 4 dialogs under
`G_DEBUG=fatal-criticals`:

```sh
G_DEBUG=fatal-criticals GDK_BACKEND=x11 GSK_RENDERER=cairo \
  ABI_TEST_PLUGIN_DIR="$PWD/build/plugins" \
  xvfb-run -a ./build/src/abiword-ui-smoke
```

## Parser fuzzing (libFuzzer + ASan/UBSan)

Configure with Clang and `-Dfuzz=true -Db_sanitize=address,undefined`:

```sh
CC=clang CXX=clang++ meson setup build-fuzz -Dfuzz=true \
  -Db_sanitize=address,undefined -Db_lundef=false -Dtests=false
meson compile -C build-fuzz
ABI_TEST_PLUGIN_DIR="$PWD/build-fuzz/plugins" \
  GDK_BACKEND=x11 xvfb-run -a ./build-fuzz/src/abiword-fuzz \
  src/wp/test/fuzz/corpus -max_total_time=30
```

## Automated 100+ page CLI benchmark

`tools/bench_cli.py` generates a deterministic ~117-page `.abw` document and
measures CLI exports (`pdf`, `docx`, `odt`, `rtf`) with structural validation:

```sh
python3 tools/bench_cli.py --abiword ./build/src/abiword --min-pages 100
```

## Environment variables

- `ABI_TEST_SRC_DIR`: source tree root for locating test fixtures and nibs.
- `ABI_TEST_PLUGIN_DIR`: directory containing compiled plugins (`.so` / `.dll`).
- `ABI_DEBUG_SILENT`: set to `1` to silence `UT_DEBUGMSG()` and assertions in debug builds.
