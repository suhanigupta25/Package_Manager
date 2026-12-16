
cmake_minimum_required(VERSION 3.16)

project(safepkg VERSION 0.1.0 LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# ==========================================
# Dependencies
# ==========================================

FetchContent_Declare(
    cpr
    GIT_REPOSITORY https://github.com/libcpr/cpr.git
    GIT_TAG 1.11.2
)
FetchContent_MakeAvailable(cpr)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)
FetchContent_MakeAvailable(json)

find_package(LibArchive REQUIRED)

# ==========================================
# Main Application
# ==========================================

add_executable(safepkg
    src/main.cpp
    src/commands/InitCommand.cpp
    src/commands/ListCommand.cpp
    src/commands/AuditCommand.cpp
    src/commands/InstallCommand.cpp
    src/commands/UninstallCommand.cpp
    src/cli/CommandParser.cpp
    src/installer/PackageInstaller.cpp
    src/installer/InstallTransaction.cpp
    src/utils/HttpClient.cpp
    src/utils/Integrity.cpp
    src/utils/ArchiveExtractor.cpp
    src/resolver/DependencyResolver.cpp
    src/resolver/VersionResolver.cpp
    src/manifest/ManifestManager.cpp
    src/security/OsvClient.cpp
    src/security/InstalledPackages.cpp
    src/security/AuditReport.cpp
    src/lockfile/LockfileManager.cpp
)

target_include_directories(safepkg PRIVATE
    src
    src/cli
    src/installer
    src/utils
    src/resolver
    src/manifest
    src/security
    src/lockfile
)
target_compile_definitions(safepkg PRIVATE
    SAFEPKG_VERSION="${PROJECT_VERSION}"
)
target_link_libraries(safepkg PRIVATE
    cpr::cpr
    nlohmann_json::nlohmann_json
    LibArchive::LibArchive
)

# ==========================================
# Test 1: Resolver
# ==========================================

add_executable(resolver_test
    tests/resolver_test.cpp
    src/resolver/DependencyResolver.cpp
    src/resolver/VersionResolver.cpp
)

target_include_directories(resolver_test PRIVATE
    src
    src/resolver
    src/lockfile
)

target_link_libraries(resolver_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Test 2: OSV Security
# ==========================================

add_executable(osv_test
    tests/osv_test.cpp
    src/security/OsvClient.cpp
    src/security/AuditReport.cpp
    src/resolver/VersionResolver.cpp
)

target_include_directories(osv_test PRIVATE
    src
    src/security
    src/resolver
)

target_link_libraries(osv_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Test 3: Lockfile
# ==========================================

add_executable(lockfile_test
    tests/lockfile_test.cpp
    src/lockfile/LockfileManager.cpp
)

target_include_directories(lockfile_test PRIVATE
    src
    src/lockfile
)

target_link_libraries(lockfile_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Test 4: Reachable Packages
# ==========================================

add_executable(reachable_packages_test
    tests/reachable_packages_test.cpp
    src/resolver/DependencyResolver.cpp
    src/resolver/VersionResolver.cpp
)

target_include_directories(reachable_packages_test PRIVATE
    src
    src/resolver
    src/lockfile
)

target_link_libraries(reachable_packages_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Test 5: Install Transaction
# ==========================================

add_executable(install_transaction_test
    tests/install_transaction_test.cpp
    src/installer/InstallTransaction.cpp
)

target_include_directories(install_transaction_test PRIVATE
    src
    src/installer
    src/utils
)

target_link_libraries(install_transaction_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Test 6: Integrity
# ==========================================

add_executable(integrity_test
    tests/integrity_test.cpp
    src/utils/Integrity.cpp
)

target_include_directories(integrity_test PRIVATE
    src
    src/utils
)

# ==========================================
# Test 7: Locked Packages
# ==========================================

add_executable(locked_packages_test
    tests/locked_packages_test.cpp
    src/resolver/DependencyResolver.cpp
    src/resolver/VersionResolver.cpp
)

target_include_directories(locked_packages_test PRIVATE
    src
    src/resolver
    src/lockfile
)

target_link_libraries(locked_packages_test PRIVATE
    nlohmann_json::nlohmann_json
)

# ==========================================
# Register Tests
# ==========================================

add_test(NAME resolver_test COMMAND resolver_test)
add_test(NAME osv_test COMMAND osv_test)
add_test(NAME lockfile_test COMMAND lockfile_test)
add_test(NAME reachable_packages_test COMMAND reachable_packages_test)
add_test(NAME install_transaction_test COMMAND install_transaction_test)
add_test(NAME integrity_test COMMAND integrity_test)
add_test(NAME locked_packages_test COMMAND locked_packages_test)

add_test(
    NAME locked_install_integration
    COMMAND bash
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/locked_install_scenarios.sh
        $<TARGET_FILE:safepkg>
)