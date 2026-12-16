# SafePkg

**A lightweight package manager built in C++17**

[![CI](https://github.com/suhanigupta25/Package_Manager/actions/workflows/ci.yml/badge.svg)](https://github.com/suhanigupta25/Package_Manager/actions/workflows/ci.yml)

SafePkg is a command-line package manager that installs packages from the npm registry, resolves direct and transitive dependencies, and maintains a lockfile for reproducible installations.

The project focuses on the engineering challenges behind package management: dependency resolution, version constraints, transactional filesystem operations, package integrity, and vulnerability auditing.

> SafePkg is an educational systems-programming project. It is not intended to be a drop-in replacement for npm.

## Features

- **Dependency resolution:** Resolves direct and transitive package dependencies.
- **Version constraints:** Supports common version range forms, including `^`, `~`, `>=`, and wildcards.
- **Manifest and lockfile:** Maintains `safepkg.json` and `safepkg-lock.json`.
- **Reproducible installs:** Uses exact versions recorded in the lockfile.
- **Transactional installation:** Stages package installations and supports rollback when an installation fails.
- **Package integrity:** Verifies registry-provided SHA-512 integrity values before archive extraction.
- **Security auditing:** Checks installed packages against the OSV vulnerability database.
- **Dependency-aware uninstall:** Removes packages that are no longer reachable from the remaining dependencies.
- **Metadata caching:** Avoids unnecessary repeated registry metadata requests.

## How it works

```mermaid
flowchart TD
    A[CLI] --> B[Command Handler]
    B --> C[Dependency Resolver]
    C --> D[Registry Metadata]
    C --> E[Lockfile Manager]
    D --> F[Package Installer]
    F --> G[Integrity Verification]
    G --> H[Archive Extraction]
    H --> I[Install Transaction]
    I --> J[node_modules]
    B --> K[Security Audit]
    K --> L[OSV API]
    B --> M[Uninstall]
    M --> N[Dependency Reachability]
```

The resolver builds a dependency graph and evaluates the version requirements introduced by package dependencies. The installer stages the resolved packages and uses a transaction to manage installation changes and rollback.

## Technology stack

| Technology | Purpose |
|---|---|
| C++17 | Core implementation |
| CMake | Build system and test configuration |
| CPR | HTTP requests |
| nlohmann/json | JSON parsing and serialization |
| LibArchive | Package archive extraction |
| OSV API | Vulnerability information |
| GitHub Actions | Continuous integration |

## Getting started

### Prerequisites

- C++17-compatible compiler
- CMake 3.16 or newer
- Git
- LibArchive development files
- Internet connection for dependency fetching and registry access

On Ubuntu/Debian:

```bash
sudo apt update
sudo apt install build-essential cmake git libarchive-dev
```

CPR and nlohmann/json are fetched automatically through CMake FetchContent.

### Build from source

```bash
git clone https://github.com/suhanigupta25/Package_Manager.git
cd Package_Manager

cmake -S . -B build
cmake --build build --parallel
```

The executable is generated at:

```bash
./build/safepkg
```

## CLI usage

Run the following commands from the directory where you want to manage packages.

| Command | Description |
|---|---|
| `safepkg init` | Initialize a project manifest |
| `safepkg install <package>` | Install a package |
| `safepkg install <package>@<range>` | Install a package satisfying a version range |
| `safepkg install` | Install dependencies using the project manifest and lockfile |
| `safepkg list` | List installed packages |
| `safepkg uninstall <package>` | Uninstall a package and prune unreachable dependencies |
| `safepkg audit` | Check installed packages for known vulnerabilities |
| `safepkg --help` | Display command usage |
| `safepkg --version` | Display the version |

Examples:

```bash
./build/safepkg init

./build/safepkg install express
./build/safepkg install express@^5.0.0

./build/safepkg list
./build/safepkg audit

./build/safepkg uninstall express
```

### Lockfile-based installation

After dependencies have been resolved and recorded in `safepkg-lock.json`, running:

```bash
./build/safepkg install
```

uses the existing lockfile to install the recorded package versions.

## Design decisions

### Flat dependency layout

SafePkg uses a flat `node_modules` directory rather than creating nested dependency directories.

When multiple dependencies require incompatible versions of the same package, the resolver reports a conflict instead of silently selecting an incompatible version.

### Transactional installation

Installation is treated as a multi-step operation rather than a sequence of independent extractions.

The transaction mechanism stages package changes, manages existing installation backups, commits successful changes, and restores the previous state when an installation fails.

### Integrity verification

Before extraction, package archives are checked against the SHA-512 integrity value supplied by registry metadata. Packages without the required integrity metadata are rejected.

### Dependency-aware uninstall

Uninstallation considers the remaining dependency graph. Packages that are still reachable from other direct dependencies are retained; unreachable packages can be pruned.

## Project structure

```text
Package_Manager/
├── src/
│   ├── cli/          # Command-line parsing
│   ├── commands/     # init, install, list, uninstall, audit
│   ├── installer/   # Package installation and transactions
│   ├── lockfile/    # Lockfile management
│   ├── manifest/    # Project manifest management
│   ├── resolver/    # Dependency and version resolution
│   ├── security/    # OSV auditing and installed package discovery
│   └── utils/       # HTTP, integrity and archive utilities
├── tests/
├── .github/
│   └── workflows/
│       └── ci.yml
├── CMakeLists.txt
└── README.md
```

## Testing

Build and run the test suite:

```bash
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The CTest suite registers eight test cases covering:

- Dependency and version resolution
- OSV client and audit behavior
- Lockfile handling
- Dependency reachability
- Installation transactions and rollback
- SHA-512 integrity verification
- Locked package validation
- Locked-install integration scenarios

GitHub Actions automatically configures, builds, and tests the project on pushes and pull requests targeting `main`.

## Current scope and limitations

SafePkg intentionally implements a smaller feature set than npm.

- It is not fully npm-compatible.
- Scoped package names are not currently supported.
- Nested `node_modules` installations are not implemented.
- Incompatible dependency versions are rejected rather than installed side by side.
- Security audit results depend on the vulnerability information returned by the OSV service.

These limitations keep the project focused on implementing and demonstrating core package-management concepts.

## Project goals

SafePkg was developed to explore the internal engineering challenges of package managers, particularly dependency graph resolution, reproducible installations, safe filesystem operations, and package security.

The implementation prioritizes understandable architecture, explicit failure handling, and testable components over complete npm compatibility.