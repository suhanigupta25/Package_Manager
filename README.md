

# SafePkg

SafePkg is a lightweight package manager written in **C++17**. It installs packages from the npm registry, resolves dependency trees, records reproducible package versions in a lockfile, verifies package integrity, and checks installed dependencies for known vulnerabilities.

> SafePkg is an educational project and is not a drop-in replacement for npm.

## Features

- **Dependency resolution** — resolves direct and transitive dependencies.
- **Version ranges** — supports `^`, `~`, `>=`, and wildcards.
- **Manifest and lockfile** — maintains `safepkg.json` and `safepkg-lock.json`.
- **Locked installs** — installs exact versions from the lockfile.
- **Transactional installation** — stages packages and rolls back failed installations.
- **SHA-512 integrity verification** — verifies package archives before extraction.
- **Security auditing** — checks installed packages against the OSV vulnerability database.
- **Dependency-aware uninstall** — prunes packages no longer required.
- **Metadata caching** — avoids repeated registry metadata requests.

## Requirements

- C++17-compatible compiler
- CMake 3.16+
- Git
- LibArchive development files
- Internet connection

On Ubuntu/Debian:

```bash
sudo apt update
sudo apt install build-essential cmake git libarchive-dev
```

CPR and nlohmann/json are fetched through CMake FetchContent.

## Build

```bash
git clone https://github.com/suhanigupta25/Package_Manager.git
cd Package_Manager

cmake -S . -B build
cmake --build build -j
```

Executable: `build/safepkg`

## Usage

Run commands from the project directory.

### Initialize

```bash
safepkg init
```

Creates `safepkg.json`.

### Install

```bash
safepkg install express
safepkg install express@^5.0.0
safepkg install
```

With no package arguments, SafePkg uses the existing lockfile when available. Otherwise, it resolves manifest dependencies and generates a lockfile.

### List packages

```bash
safepkg list
```

### Security audit

```bash
safepkg audit
```

Checks installed packages against OSV and reports known vulnerabilities.

### Uninstall

```bash
safepkg uninstall express
```

Updates the manifest and lockfile, then removes packages no longer required by remaining dependencies.

### Help and version

```bash
safepkg --help
safepkg --version
```

## Project structure

| Component | Responsibility |
|---|---|
| `src/cli/` | Command-line parsing |
| `src/commands/` | CLI command implementations |
| `src/manifest/` | Manifest management |
| `src/resolver/` | Dependency and version resolution |
| `src/installer/` | Package downloads, staging, installation and rollback |
| `src/lockfile/` | Lockfile management |
| `src/security/` | OSV vulnerability auditing |
| `src/utils/` | HTTP, archive extraction and integrity utilities |

## Installation behavior

SafePkg uses a flat `node_modules` layout. It does not create nested dependency directories. If two dependencies require incompatible versions of the same package, resolution fails instead of silently installing an incompatible version.

Package archives must have registry-provided SHA-512 integrity metadata. Archives are verified before extraction.

## Tests

Run the test suite:

```bash
ctest --test-dir build --output-on-failure
```

The suite covers:

- Dependency resolution
- OSV client and audit behavior
- Lockfile handling
- Reachable-package calculation
- Installation transactions and rollback
- Integrity verification
- Locked package validation and integration scenarios

## Current limitations

- Not fully npm-compatible.
- Scoped package names are not currently supported.
- Nested `node_modules` installations are not implemented.
- Conflicting dependency versions are rejected rather than installed in nested directories.

## License

No license has been specified for this repository yet.

