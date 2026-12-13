RGSS Decryptor CLI
==================

Standalone, zero-dependency C11 Command-Line RGSS<sup>1</sup> Decryptor & Packer

* Native C11 implementation (no .NET, Mono, or external library dependencies required)
* Unpacks & repacks `.rgssad`, `.rgss2a`, and `.rgss3a` archives
* Native Windows UTF-16 path support (`_wfopen`, `FindFirstFileW`, `CommandLineToArgvW`) for Japanese & Unicode RPG Maker filenames
* Responsive terminal info dump table (`-i` / no extraction) that automatically adapts to narrow mobile screens (e.g., Termux) and prints a summary footer
* Cross-platform path handling (Arch Linux, Termux/Android, macOS, Windows)
* Built-in path-traversal protection, case-insensitive collision detection, and truncated-file verification
* Optional RPG Maker project file generation (`Game.rxproj`, `Game.rvproj`, `Game.rvproj2`)
* Dark-terminal friendly ANSI color output with automatic TTY & `NO_COLOR` detection

<sub><sup>1: RPG Maker XP/VX/VXAce Archives</sup></sub>

### **Usage**
----
Unpack an archive:

```bash
rgssdecrypter [options] <RgssArchive>
```

Repack a folder into an archive:

```bash
rgssdecrypter --pack <Folder> <OutputArchive>
# or
rgssdecrypter --repack <Folder> <OutputArchive>
```

### **Options**
---

| Short | Full | Description |
|-------|------|-------------|
| `-h` | `--help` | Displays Help Message |
| `-v` | `--version` | Displays Version Information (`v1.1`) |
| `-i` | `--info` | Dumps Archive Information Only (responsive table + size summary) |
| `-o` | `--output <dir>` | Output Directory (defaults to the archive's directory) |
| `-p` | `--proj` / `--project` | Creates RPG Maker Project File (`Game.rxproj`/`rvproj`/`rvproj2`) |
| `-s` | `--suppress` | Suppresses per-file extraction/packing output |
| — | `--pack <dir> <out>` | Packs an extracted directory into `.rgssad`, `.rgss2a`, or `.rgss3a` |
| — | `--repack <dir> <out>` | Alias for `--pack` |
| — | `--` | Marks the end of CLI options (useful for filenames starting with `-`) |

### **Environment Variables**
---

* **`NO_COLOR`**: Set to any non-empty value (e.g., `NO_COLOR=1`) to disable ANSI color output. Color codes are also automatically disabled when stdout/stderr is piped or redirected to a file, or when `TERM=dumb`.
* **`COLUMNS`**: Optional fallback terminal column width used when formatting the `-i` info table if stdout is not attached to a TTY.

### **Examples**
---

Extract an archive directly into its current directory and create the RPG Maker project file:

```bash
rgssdecrypter -p Game.rgss3a
```

Extract an archive into a custom subdirectory:

```bash
rgssdecrypter -o Extracted Game.rgss3a
```

Inspect archive contents (offsets, file sizes, decryption keys, and total summary) without extracting:

```bash
rgssdecrypter -i Game.rgss3a
```

Repack an extracted game directory back into an encrypted RGSS3 archive:

```bash
rgssdecrypter --repack ./GameFolder Game.rgss3a
```

### **Download Prebuilt Binaries**
---

Prebuilt stripped binaries (including standalone static builds for Linux and Windows) and `SHA256SUMS.txt` are available on the **Releases** page:

* `rgssdecrypter-linux-x86_64` / `rgssdecrypter-linux-x86_64-static`
* `rgssdecrypter-windows-x86_64.exe` / `rgssdecrypter-windows-x86_64-static.exe`
* `rgssdecrypter-macos-arm64`

### **Build & Install**
---

Requires only a standard C11 compiler (`gcc`, `clang`, or MSVC) and `make`. Release builds are automatically stripped of debug symbols and require no external libraries (`-lm` removed).

#### Arch Linux / Desktop Linux
```bash
make
sudo make install
```

#### Termux (Android)
```bash
pkg install clang make
make
make install
```
*(Note: Run `termux-setup-storage` once if unpacking or repacking files inside `/sdcard`.)*

#### Windows (MSYS2 / MinGW-w64)
```bash
make
```

#### Custom Version Override & Debug Build (AddressSanitizer & UBSan)
```bash
make VERSION=1.2
make debug
```

### **Changelog (From Original C# Release)**
---
* **v1.2 Backward compatibility with C# build:** Added compatibility for `--proj` flags which is missing from this rewrite. So old wrapper script will still work using either `-p | --proj | --project` flags without a need to update.
* **Native Windows UTF-16 & Japanese Path Support:** Added `_wfopen`, `_wmkdir`, `_waccess`, `FindFirstFileW`, and `CommandLineToArgvW` wrappers on Windows so Japanese and Unicode RPG Maker filenames extract and repack cleanly on any system locale.
* **Responsive Info Table (`-i`):** Dynamically scales the filename column to terminal width (`TIOCGWINSZ` / Windows Console API / `COLUMNS`), switches to a compact 3-column layout (`Num | Name | Size`) on narrow mobile screens (< 58 columns), uses UTF-8 codepoint-aware left-ellipsis truncation, and prints a human-readable total size footer.
* **Performance & Safety Hardening:** Keeps the archive stream open across file extractions, detects case-insensitive filename collisions when packing, validates entry paths inside `rgss_lib`, and removes the `<math.h>` / `-lm` dependency.
* **v1.1 Terminal UI & CLI Polish:** Added dark-theme friendly ANSI color output across info tables, help screens, and extraction/packing banners; added automatic TTY and `NO_COLOR` detection; added `-v` / `--version` flag and `Makefile` `VERSION` macro injection.
* **Rewritten in C11:** Removed all .NET / Mono dependencies for fast, small, stripped native binaries.
* **Cross-Platform Path Normalization:** Automatically converts internal Windows `\` separators to OS-native separators during extraction and back to `\` during repacking.
* **Security & Integrity Checks:** Blocks path-traversal entries (`..`, leading slashes, drive prefixes, control characters), enforces strict path length bounds, and fails with exit code `1` on incomplete/truncated files.
* **Archive Repacking:** Added `--pack` / `--repack` support for rebuilding `.rgssad`, `.rgss2a`, and `.rgss3a` archives.
* **Multi-OS CI & Static Releases:** Added GitHub Actions builds, ASan/UBSan checks, and UTF-16 round-trip verification tests for Linux, macOS, and Windows (including `-static` standalone binaries and `SHA256SUMS.txt`).
* **Removed Windows-Only Shell Integration:** Dropped `--register` / `--unregister` registry context menu handlers in favor of cross-platform CLI portability.
