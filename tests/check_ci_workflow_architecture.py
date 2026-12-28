#!/usr/bin/env python3
from pathlib import Path
import json
import re
import subprocess

WORKFLOWS = Path('.github/workflows')
workflow_paths = sorted((*WORKFLOWS.glob('*.yml'), *WORKFLOWS.glob('*.yaml')))
for workflow in workflow_paths:
    subprocess.run(['ruby', '-e', "require 'yaml'; YAML.load_file(ARGV[0])", str(workflow)], check=True)


def job_env_runner_context_lines(workflow_text):
    """Return lines using the unavailable runner context in a job-level env mapping."""
    mapping_stack = []
    invalid_lines = []
    mapping_key = re.compile(r'^( *)([A-Za-z0-9_-]+):')
    runner_context = re.compile(r'\$\{\{\s*runner\.')

    for line_number, line in enumerate(workflow_text.splitlines(), start=1):
        if not line.strip() or line.lstrip().startswith('#'):
            continue

        indentation = len(line) - len(line.lstrip(' '))
        while mapping_stack and mapping_stack[-1][0] >= indentation:
            mapping_stack.pop()

        match = mapping_key.match(line)
        if match:
            mapping_stack.append((indentation, match.group(2)))

        path = [key for _, key in mapping_stack]
        if len(path) >= 3 and path[0] == 'jobs' and path[2] == 'env' and runner_context.search(line):
            invalid_lines.append(line_number)

    return invalid_lines



# GitHub Packages is a second, centrally configured cache layer with one trusted writer.
all_workflows = {path.name: path.read_text() for path in workflow_paths}

# Core/MVR coverage runs the complete Linux test suite and needs its runtime locales.
coverage = all_workflows['core-mvr-coverage.yml']
for workflow, command, prefix in [
    ('core-mvr-coverage.yml', 'mkdir -p', '$'),
    ('windows-installer.yml', 'New-Item -ItemType Directory', '$env:'),
]:
    text = all_workflows[workflow]
    first_use = min(text.index(marker) for marker in (
        'bootstrap-vcpkg.', 'vcpkg_install_retry.py', 'setup_vcpkg_github_packages.py'
    ) if marker in text)
    lines = text[:first_use].splitlines()
    for path in ('VCPKG_DOWNLOADS', 'VCPKG_INSTALLED', 'VCPKG_PACKAGES', 'VCPKG_BINARY_CACHE'):
        assert any(line.strip().startswith(command) and prefix + path in line
                   and (prefix == '$' or '-Force' in line) for line in lines), (
            f'{workflow} must create {path} before bootstrap even with a cold cache')
    assert any('mkdir -p "$CI_LOG_DIR"' in line for line in lines)
    assert text.count('actions/cache/restore@v5') == text.count('actions/cache/save@v5') == 2

coverage_preflight = coverage[
    coverage.index('      - name: Validate Linux test tools and locale'):
    coverage.index('      - name: Read pinned vcpkg baseline')
]
assert 'sudo locale-gen es_ES.UTF-8 fr_FR.UTF-8 de_DE.UTF-8 zh_CN.UTF-8 it_IT.UTF-8 pt_BR.UTF-8' in coverage_preflight, (
    'Core/MVR coverage must generate all complete release locales'
)
for locale_name, locale_pattern in [
    ('es_ES.UTF-8', '^es_ES.utf8$'),
    ('fr_FR.UTF-8', '^fr_FR.utf8$'),
    ('de_DE.UTF-8', '^de_DE.utf8$'),
    ('zh_CN.UTF-8', '^zh_CN.utf8$'),
    ('it_IT.UTF-8', '^it_IT.utf8$'),
    ('pt_BR.UTF-8', '^pt_BR.utf8$'),
]:
    assert re.search(
        rf"locale -a \| grep -qi ['\"]{re.escape(locale_pattern)}['\"]",
        coverage_preflight,
    ), f'Core/MVR coverage must verify {locale_name} availability'
assert coverage.index('Validate Linux test tools and locale') < coverage.index('Run registered tests')

# The runner context exists after scheduling, so it cannot be evaluated in jobs.<job_id>.env.
for name, workflow_text in all_workflows.items():
    invalid_lines = job_env_runner_context_lines(workflow_text)
    assert not invalid_lines, f'{name} job-level env uses runner context on lines {invalid_lines}'

# Every workflow invocation must satisfy the retry helper's required logging contract.
for name, workflow_text in all_workflows.items():
    lines = workflow_text.splitlines()
    for index, line in enumerate(lines):
        if '.github/scripts/vcpkg_install_retry.py' not in line or not re.search(r'\bpython(?:3)?\b', line):
            continue
        command_lines = [line]
        while command_lines[-1].rstrip().endswith(('\\', '`')) and index + len(command_lines) < len(lines):
            command_lines.append(lines[index + len(command_lines)])
        command = ' '.join(command_lines)
        assert re.search(r'(?:^|\s)--log(?:\s|=)', command), f'{name} vcpkg_install_retry.py invocation must pass --log'
writers = [name for name, text in all_workflows.items() if re.search(r'packages:\s*write', text)]
assert writers == ['vcpkg-binary-cache.yml'], f'only the warming workflow may publish packages: {writers}'
assert all('pull_request_target' not in text for text in all_workflows.values())
assert all(not re.search(r'secrets\.[A-Z0-9_]*(?:PAT|PERSONAL_ACCESS_TOKEN)', text, re.IGNORECASE) for text in all_workflows.values())
remote = all_workflows['vcpkg-binary-cache.yml']
prerequisites = Path('.github/scripts/install_vcpkg_build_prerequisites.sh').read_text()
assert 'apt=(env DEBIAN_FRONTEND=noninteractive TZ=Etc/UTC apt-get)' in prerequisites, 'root Linux prerequisite installation must remain non-interactive'
assert 'apt=(sudo env DEBIAN_FRONTEND=noninteractive TZ=Etc/UTC apt-get)' in prerequisites, 'sudo Linux prerequisite installation must explicitly preserve the non-interactive environment'
for needle in ['contents: read', 'packages: write', 'workflow_dispatch:', 'branches: [main]', '--mode readwrite', 'x64-windows', 'x64-linux', 'arm64-osx']:
    assert needle in remote, f'warming workflow is missing {needle}'
for needle in ['concurrency:', 'group: perastage-vcpkg-binary-cache', 'cancel-in-progress: false']:
    assert needle in remote, f'warming workflow must serialize package writers without cancellation: {needle}'
for needle in ['preflight:', 'needs: preflight', 'github.ref', 'refs/heads/main',
               'Require the trusted main branch', 'ref: ${{ github.sha }}']:
    assert needle in remote, f'warming workflow must enforce trusted main checkout: {needle}'
assert remote.index('preflight:') < remote.index('  warm:')
for needle in ['Resolve macOS SDK cache identity', 'identity=${sdk_identity}',
               'MACOS_SDK_PATH=${current_sdk_path}', 'MACOS_SDK_REALPATH=${current_sdk_realpath}',
               'VCPKG_CACHE_SCOPE=sdk-${sdk_identity}', 'macos_sdk_cache_guard.py',
               '--current-sdk "$MACOS_SDK_PATH"']:
    assert needle in remote, f'warming workflow is missing macOS cache boundary: {needle}'
assert remote.index('Guard restored macOS SDK metadata') < remote.index('Install and publish vcpkg packages')
assert 'vcpkg_cache_contract.py identity' in remote
assert '--triplet "${{ matrix.triplet }}"' in remote
assert 'job.status' not in remote, 'job success must not be reported as independent publication verification'
assert '--install-outcome "${{ steps.vcpkg-install.outcome }}"' in remote
assert 'not independently verified' in remote
assert '.github/scripts/install_vcpkg_build_prerequisites.sh linux' in remote
assert '.github/scripts/install_vcpkg_build_prerequisites.sh macos' in remote
linux_packages = [
    'build-essential', 'cmake', 'ninja-build', 'pkg-config', 'python3-venv', 'autoconf',
    'automake', 'bison', 'libtool', 'libx11-dev', 'libxi-dev', 'libxtst-dev',
    'libxrender-dev', 'libgtk-3-dev', 'libglib2.0-dev', 'libsecret-1-dev',
    'libpango1.0-dev', 'libatk1.0-dev', 'libcairo2-dev',
    'libgdk-pixbuf-2.0-dev', 'libxkbcommon-dev', 'libgl1-mesa-dev',
    'libglu1-mesa-dev', 'mono-complete',
]
for package in linux_packages:
    assert package in prerequisites, f'shared Linux vcpkg prerequisites are missing {package}'
for tool in ['autoconf', 'autoconf-archive', 'automake', 'gettext', 'libtool', 'ninja', 'ripgrep']:
    assert re.search(rf'brew install[^\n]*\b{re.escape(tool)}\b', prerequisites), f'shared macOS vcpkg prerequisites are missing {tool}'
assert 'command -v mono >/dev/null || brew install mono' in prerequisites
diagnostic_section = remote[remote.index('Upload vcpkg failure diagnostics'):remote.index('Save vcpkg downloads cache')]
for path in ['out/ci-logs/**', 'vcpkg/buildtrees/**/*.log', 'vcpkg/buildtrees/**/config-*.txt',
             'vcpkg/buildtrees/**/issue_body.md', '.vcpkg-cache/installed/vcpkg/issue_body.md']:
    assert path in diagnostic_section, f'warming failure diagnostics are missing {path}'
for exclusion in ['!**/NuGet.Config', '!**/*token*', '!**/*credential*', '!**/*authorization*']:
    assert exclusion in diagnostic_section, f'warming diagnostics must exclude credential material: {exclusion}'
install_section = remote[remote.index('Install and publish vcpkg packages'):remote.index('Upload vcpkg failure diagnostics')]
assert 'continue-on-error' not in install_section and '|| true' not in install_section
assert '-SkipDuplicate' not in remote, 'the pinned vcpkg publisher must not have failures broadly suppressed'
for forbidden in ['cmake --build', 'ctest', 'Configure CMake', 'pull_request_target']:
    assert forbidden not in remote, f'warming workflow must not contain {forbidden}'
consumers = ['ci-tests.yml', 'windows-installer.yml', 'linux-installer.yml', 'macos-installer.yml', 'macos-15-manual-installer.yml']
for name in consumers:
    text = all_workflows[name]
    assert 'packages: read' in text and 'packages: write' not in text
    assert '--mode read' in text and 'setup_vcpkg_github_packages.py' in text
for name in ['main-patch-test-build.yml', 'minor-draft-release.yml', 'compatibility-builds.yml']:
    assert 'packages: read' in all_workflows[name], f'{name} must grant reusable consumers package read access'
helper = Path('.github/scripts/setup_vcpkg_github_packages.py').read_text()
assert 'https://nuget.pkg.github.com/PeramatoG/index.json' in helper
assert 'https://github.com/PeramatoG/Perastage' in helper
assert 'defaultPushSource={FEED_URL}' in helper
assert '["setApiKey", token, "-Source", FEED_URL' in helper
assert 'ET.parse(config)' in helper
assert 'validate_config(config, args.mode)' in helper
assert 'validation.stdout' not in helper, 'structural validation must not depend on human-oriented NuGet output'
assert '["list", "-Source"' not in helper, 'setup must not query packages to validate NuGet configuration'
assert helper.index('files,{Path(args.local_cache).resolve()},readwrite') < helper.index('nugetconfig')
assert sum(text.count('nuget.exe') for text in all_workflows.values()) == 0, 'NuGet setup must remain centralized'
assert 'arch-package.yml' not in consumers and '--mode read' not in all_workflows['arch-package.yml'], 'Arch must remain local-only'

# vcpkg caches must be restored and explicitly saved before later build/test/package steps can fail.
VCPKG_WORKFLOWS = ['ci-tests.yml', 'windows-installer.yml', 'linux-installer.yml', 'macos-installer.yml', 'macos-15-manual-installer.yml', 'arch-package.yml']
for name in VCPKG_WORKFLOWS:
    text = (WORKFLOWS / name).read_text()
    assert 'actions/cache@v5' not in text, f'{name} must not use automatic post-job vcpkg cache saves'
    assert 'actions/cache/restore@v5' in text and 'actions/cache/save@v5' in text, f'{name} must use explicit cache restore/save actions'
    assert "hashFiles('vcpkg.json', 'vcpkg-configuration.json')" in text, f'{name} must key vcpkg caches from dependency inputs only'
    assert not re.search(r"hashFiles\([^)]*\.github/workflows/[^)]*\)", text), f'{name} must not hash workflow files into vcpkg keys'
    assert 'vcpkg-downloads-v3-' in text and ('vcpkg-compiled-' in text or 'vcpkg_cache_contract.py identity' in text), f'{name} must use a documented vcpkg cache schema'
    assert '.vcpkg-cache/downloads' in text, f'{name} must keep downloads in a separate cache'
    assert '.vcpkg-cache/installed' in text or '.vcpkg-cache\\installed' in text, f'{name} must retain the installed vcpkg path'
    assert '.vcpkg-cache/packages' in text or '.vcpkg-cache\\packages' in text, f'{name} must retain the packages path'
    assert '.vcpkg-cache/binary' in text or '.vcpkg-cache\\binary' in text, f'{name} must cache the file-based binary cache'
    assert 'VCPKG_BINARY_SOURCES: clear;files,' in text and ',readwrite' in text, f'{name} must preserve the local vcpkg binary cache'
    assert 'steps.vcpkg-cache.outputs.cache-primary-key' in text, f'{name} must report the restore primary key'
    assert 'write_vcpkg_cache_summary.py' in text, f'{name} must summarize vcpkg cache behavior'
    assert not re.search(r'vcpkg-(?:downloads|compiled)-v3[^\n]*(?:debug|release)', text, re.IGNORECASE), f'{name} must not split ABI-compatible vcpkg caches by Debug/Release labels'
    for cache_block in re.findall(r'uses: actions/cache/(?:restore|save)@v5[\s\S]{0,360}', text):
        assert not re.search(r'(?:^|\n)\s*(?:build|out|CTest|Testing/Temporary)(?:/|\\|$)', cache_block), f'{name} must not add build or test outputs to vcpkg cache paths'
    install_pos = text.index('vcpkg_install_retry.py')
    save_pos = text.index('Save vcpkg binary archives' if name == 'ci-tests.yml' else 'Save vcpkg installed packages and binary archives', install_pos)
    later_needles = ['Configure CMake', 'Configure Debug tests', 'Configure Windows Debug tests', 'Configure macOS Debug tests', 'Build Arch package', 'Build project', 'Run complete CTest suite']
    later_positions = [text.find(needle, save_pos) for needle in later_needles if text.find(needle, save_pos) != -1]
    assert later_positions and save_pos < min(later_positions), f'{name} must save compiled vcpkg cache before configure/build/test/package steps'

ci_text = (WORKFLOWS / 'ci-tests.yml').read_text()
win_installer = (WORKFLOWS / 'windows-installer.yml').read_text()
linux_installer = (WORKFLOWS / 'linux-installer.yml').read_text()
assert 'vcpkg-compiled-v3-${{ runner.os }}-${{ runner.arch }}-x64-windows-default-' in win_installer
assert 'vcpkg-compiled-v4-${{ runner.os }}-${{ runner.arch }}-x64-linux-appimage-jammy-gcc11-' in linux_installer
assert 'vcpkg-compiled-v3-${{ runner.os }}-${{ runner.arch }}-x64-linux-default-' not in linux_installer, 'AppImage compiled caches must not fall back to generic Linux trees'
assert '--sdk "${{ steps.macos-sdk.outputs.identity }}"' in ci_text
assert 'vcpkg_cache_contract.py identity' in remote
assert 'vcpkg_cache_contract.py snapshot' in remote
macos_job = ci_text[ci_text.index('  macos-debug:'):]
macos_cache_section = macos_job[macos_job.index('Restore vcpkg binary archives'):macos_job.index('Define macOS sccache')]
assert 'steps.vcpkg-snapshot.outputs.key != steps.vcpkg-cache.outputs.cache-matched-key' in macos_cache_section
assert 'key: ${{ steps.vcpkg-snapshot.outputs.key }}' in macos_cache_section
assert 'path: .vcpkg-cache/binary' in macos_cache_section
assert 'vcpkg_cache_diagnostics.py --label before-install' in macos_cache_section
assert 'vcpkg_cache_diagnostics.py --label after-install' in macos_cache_section
assert '--install-log "$CI_LOG_DIR/vcpkg-install-macos-debug.log"' in macos_cache_section
assert 'arm64-osx-macos26-xcode26-' in (WORKFLOWS / 'macos-installer.yml').read_text(), 'macOS 26 installer must keep an SDK/Xcode cache boundary'
assert 'arm64-osx-macos15-deployment-${{ env.MACOSX_DEPLOYMENT_TARGET }}-' in (WORKFLOWS / 'macos-15-manual-installer.yml').read_text(), 'macOS 15 installer must keep deployment target cache boundary'
assert 'x64-linux-arch-' in (WORKFLOWS / 'arch-package.yml').read_text(), 'Arch packaging must remain isolated from Ubuntu-compatible Linux caches'
assert ci_text.count('.github/scripts/install_vcpkg_build_prerequisites.sh linux') == 1
assert ci_text.count('.github/scripts/install_vcpkg_build_prerequisites.sh macos') == 1

# The AppImage has a deliberate Jammy/GCC 11 ABI boundary independent of its host runner.
for needle in [
    'runs-on: ubuntu-26.04',
    'image: ubuntu:22.04',
    'CC: gcc-11',
    'CXX: g++-11',
    'dpkg-query -W libstdc++6',
    'g++-11 -print-file-name=libstdc++.so',
    'readlink -f "$libstdcpp_candidate"',
    "grep -qx 'GLIBCXX_3.4.30'",
    'check_appimage_abi.py squashfs-root',
    'smoke_test_appimage.sh',
    'desktop-file-validate squashfs-root/Perastage.desktop',
    'c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d',
    'https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage',
    'ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0',
    '.github/scripts/download_verified.sh',
]:
    assert needle in linux_installer, f'AppImage compatibility workflow is missing {needle}'
assert 'runs-on: ubuntu-latest' not in linux_installer
assert 'releases/download/continuous/linuxdeploy' not in linux_installer
assert 'releases/download/continuous/appimagetool' not in linux_installer
assert 'pull_request:' in linux_installer and '- vcpkg.json' in linux_installer
appimage_smoke_test = Path('.github/scripts/smoke_test_appimage.sh').read_text()
assert "xdotool search --onlyvisible --name '[Pp]erastage'" in appimage_smoke_test
assert 'xdotool search --onlyvisible --pid "$app_pid"' not in appimage_smoke_test
for needle in ['kill -0 "$app_pid"', 'xwininfo -root -tree', '_NET_WM_PID', 'WM_CLASS', 'Map State:']:
    assert needle in appimage_smoke_test, f'AppImage smoke test is missing X11 validation or diagnostics: {needle}'
for needle in [
    'fetch cmake --x-stderr-status',
    'APPIMAGE_CMAKE=$cmake_path',
    'CMake >= 3.27',
    '"$APPIMAGE_CMAKE" --preset wsl-x64-release',
    '"$APPIMAGE_CMAKE" --build --preset wsl-release-stage',
]:
    assert needle in linux_installer, f'AppImage workflow must use vcpkg-managed CMake: {needle}'
assert 'cmake --preset wsl-x64-release' not in linux_installer
assert 'cmake --build --preset wsl-release-stage' not in linux_installer
appimage_compiled_cache = linux_installer[
    linux_installer.index('Restore vcpkg installed packages and binary archives'):
    linux_installer.index('Prepare vcpkg folders')
]
assert 'x64-linux-appimage-jammy-gcc11' in appimage_compiled_cache
assert 'x64-linux-default' not in appimage_compiled_cache

ci = (WORKFLOWS / 'ci-tests.yml').read_text()
standalone_mcp = re.search(
    r'^      - name: Validate standalone MCP adapter\n(.*?)(?=^      -|\Z)',
    ci, re.MULTILINE | re.DOTALL,
)
assert standalone_mcp, 'Hosted Debug CI must exercise the standalone Rust MCP adapter'
for command in [
    'cargo fmt --manifest-path tools/mcp/Cargo.toml --check',
    'cargo test --manifest-path tools/mcp/Cargo.toml --locked',
]:
    assert command in standalone_mcp.group(1), f'Hosted MCP validation is missing {command}'
assert 'continue-on-error' not in standalone_mcp.group(1) and '|| true' not in standalone_mcp.group(1), (
    'Hosted MCP formatting and test failures must fail CI'
)
for needle in ['name: CI Debug Tests', 'push:', 'pull_request:', 'workflow_call:', 'CMAKE_BUILD_TYPE=Debug', '-DBUILD_TESTING=ON', 'cancel-in-progress: true', '-host_arch=x64 -arch=x64', 'VCPKG_TARGET_TRIPLET=x64-windows']:
    assert needle in ci, f'ci-tests.yml is missing {needle}'
assert '-DNDEBUG' in ci and 'must not compile with NDEBUG' in ci
assert 'Refusing non-MSVC compiler' in ci and all(token in ci.lower() for token in ['mingw', 'msys', 'strawberry']), 'Windows Debug CI must reject MinGW, MSYS, and Strawberry tools'

sections = {
    'linux': ci[ci.index('  linux-debug:'):ci.index('\n  windows-debug:')],
    'windows': ci[ci.index('  windows-debug:'):ci.index('\n  macos-debug:')],
    'macos': ci[ci.index('  macos-debug:'):],
}

assert '  pull_request:\n    branches:\n      - main\n' in ci, 'CI Debug must run for pull requests targeting main'
for platform, text in sections.items():
    platform_slug = f'{platform}-debug'
    telemetry_step_ids = [
        'vcpkg-downloads-cache', 'vcpkg-downloads-cache-save', 'vcpkg-cache',
        'vcpkg-cache-save', 'vcpkg-remote-cache', 'cmake-configure', 'perastage-build',
    ]
    for step_id in telemetry_step_ids:
        assert text.count(f'        id: {step_id}\n') == 1, (
            f'{platform} Debug telemetry requires exactly one {step_id} step'
        )
    for needle in [
        f'ci-telemetry-{platform_slug}.state.json',
        f'ci-telemetry-{platform_slug}.json',
        f'ci-{platform_slug}-performance-telemetry',
        'steps.vcpkg-downloads-cache.outputs.cache-hit',
        'steps.vcpkg-downloads-cache-save.outcome',
        'steps.vcpkg-cache.outputs.cache-hit',
        'steps.vcpkg-cache-save.outcome',
        'steps.vcpkg-remote-cache.outputs.remote-enabled',
        'steps.cmake-configure.outcome',
        'steps.perastage-build.outcome',
    ]:
        assert needle in text, f'{platform} Debug telemetry integration is missing {needle}'
assert 'push:\n    branches:\n      - main' in ci, 'CI Debug cache warming must trigger only on pushes to main'
assert 'cache_warming: ${{ steps.resolve.outputs.cache_warming }}' in ci
assert ci.count("if: ${{ needs.resolve-source.outputs.cache_warming != 'true' }}") == 3
assert ci.count("if: ${{ always() && needs.resolve-source.outputs.cache_warming != 'true' }}") == 3
scope_resolver = (Path('.github/scripts/resolve_sccache_scope.py')).read_text()
assert 'Cache-warming run: configure and build all Debug targets; skip CTest execution and test-result uploads.' in scope_resolver
for platform, text in sections.items():
    for needle in ['Read vcpkg baseline', 'get_vcpkg_baseline.py vcpkg.json', 'Restore vcpkg downloads', 'Restore vcpkg binary archives', 'Bootstrap vcpkg', 'vcpkg_install_retry.py', '-DVCPKG_MANIFEST_MODE=OFF', '-DBUILD_TESTING=ON', 'PERASTAGE_ENABLE_COMPILER_CACHE=ON', 'write_cmake_compiler_cache_init.py']:
        assert needle in text, f'{platform} Debug is missing {needle}'
    assert text.index('Prepare vcpkg and diagnostics directories') < text.index('Bootstrap vcpkg'), f'{platform} must create vcpkg directories before bootstrap'
    assert 'VCPKG_DOWNLOADS' in text and 'VCPKG_INSTALLED' in text and 'VCPKG_PACKAGES' in text and 'VCPKG_BINARY_CACHE' in text, f'{platform} must prepare all vcpkg directories'
    assert 'vcpkg_cache_contract.py identity' in text, f'{platform} must use the shared binary contract'
    assert ('run_and_log.py --log' in text or '--output-log' in text) and 'ctest-' in text, f'{platform} build and test logs must be captured'
    assert '--target all --verbose' in text, f'{platform} Debug must build the complete target set'

linux = sections['linux']
for needle in ['-DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"', '-DVCPKG_TARGET_TRIPLET=x64-linux', '-DVCPKG_INSTALLED_DIR="$VCPKG_INSTALLED"', '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON', 'compile_commands.json was not generated', 'es_ES.UTF-8', 'fr_FR.UTF-8', 'de_DE.UTF-8', 'zh_CN.UTF-8', 'xdpyinfo', 'xvfb-run -a', '--output-junit', '--verbose', 'ctest-inventory-linux-debug.txt', 'ctest-linux-debug-results.json', 'ci-linux-debug-test-results']:
    assert needle in linux, f'Linux Debug is missing {needle}'
policy_step = linux[linux.index('      - name: Run repository policy tests'):linux.index('      - name: Upload Linux test results')]
assert 'export PERASTAGE_TEST_PYTHON="$(command -v python3)"' in policy_step
assert policy_step.index('export PERASTAGE_TEST_PYTHON=') < policy_step.index('bash tests/check_ci_cmake_language_policy.sh')
assert 'summarize_ctest_results.py' in ci, 'CI Debug must produce compact result summaries'
assert 'LastTestsDisabled.log' in ci, 'CI Debug test-result artifacts must retain disabled-test diagnostics when present'
assert 'wxwidgets' not in linux.lower(), 'Linux Debug must not install system wxWidgets packages'

windows = sections['windows']
windows_telemetry_commands = [line for line in windows.splitlines() if '.github/scripts/ci_telemetry.py' in line]
assert windows_telemetry_commands, 'Windows Debug must invoke the CI telemetry helper'
assert all(
    line.lstrip().startswith('& "$env:PERASTAGE_PYTHON" .github/scripts/ci_telemetry.py')
    for line in windows_telemetry_commands
), 'Windows Debug telemetry must use the resolved PERASTAGE_PYTHON executable'
assert 'python .github/scripts/ci_telemetry.py' not in windows
for needle in ['$env:GITHUB_ENV', '$env:GITHUB_PATH', 'PERASTAGE_PYTHON', 'Get-Command python', 'INCLUDE', 'LIBPATH', 'VSCMD_ARG_HOST_ARCH', 'VSCMD_ARG_TGT_ARCH', 'validate_cmake_toolchain.py', '--expected-c-id MSVC', '--expected-cxx-id MSVC', '--interactive-debug-mode 0', '--timeout 120', '--output-junit', 'timeout-minutes: 180', 'ctest-inventory-windows-debug.txt', 'ctest-windows-debug-results.json', 'ci-windows-debug-test-results']:
    assert needle in windows, f'Windows Debug environment persistence is missing {needle}'
assert windows.index('Persist Visual Studio Hostx64 x64 environment') < windows.index('Configure Windows Debug tests') < windows.index('Build Windows Debug tests')
assert windows.index('Persist Visual Studio Hostx64 x64 environment') < windows.index('Restore vcpkg binary archives')
assert 'cache-identity=$cacheIdentity' in windows
assert 'msvc-$toolset-sdk-$sdk-hostx64-x64' in windows
assert windows.count('id: ctest-execution') == 1
assert 'checkpoint --phase "CTest execution" --status "${{ steps.ctest-execution.outcome' in windows

macos = sections['macos']
for needle in ['sdk-${{ steps.macos-sdk.outputs.identity }}', 'xcrun --sdk macosx --show-sdk-path', '-DCMAKE_OSX_SYSROOT="$current_sdk_path"', 'Build complete macOS test target set', 'Run complete macOS CTest suite', '--output-junit', 'summarize_ctest_failures.py', 'summarize_ctest_results.py', 'ctest-inventory-macos-debug.txt', 'ctest-macos-debug-results.json', 'ci-macos-debug-test-results']:
    assert needle in macos, f'macOS Debug is missing {needle}'
macos_build = macos[macos.index('      - name: Build complete macOS test target set'):macos.index('      - name: Capture macOS sccache statistics')]
assert '--target all --verbose' in macos_build, 'macOS Debug must build the complete target set'
for target in ['gdtf_share_security_test', 'credential_store_native_roundtrip_test']:
    assert target not in macos_build, f'macOS Debug build must not enumerate {target}'
macos_test = macos[macos.index('      - name: Run complete macOS CTest suite'):macos.index('      - name: Upload macOS test results')]
for forbidden in ['-L release-gate', '--labels release-gate', 'Build release-gate and macOS tests', 'Run release-gate and macOS tests', 'continue-on-error']:
    assert forbidden not in macos_build + macos_test, f'macOS full-suite section must not contain {forbidden}'
for platform, text in sections.items():
    assert text.count('id: ctest-execution') == 1, f'{platform} Debug must expose the CTest outcome once'
    ctest_checkpoint = text[text.index('      - name: Record telemetry — CTest execution'):]
    assert 'if: ${{ always() }}' in ctest_checkpoint[:500], f'{platform} Debug must retain failed CTest telemetry'
    assert 'steps.ctest-execution.outcome' in ctest_checkpoint[:1000], f'{platform} Debug telemetry must record the CTest outcome'

sccache_action = 'mozilla-actions/sccache-action@9e7fa8a12102821edf02ca5dbea1acd0f89a2696 # v0.0.10'
assert ci.count(sccache_action) == 3, 'each Debug platform must use the reviewed sccache action commit'
assert ci.count('version: v0.15.0') == 3, 'each Debug platform must pin sccache v0.15.0'
for platform, text in sections.items():
    for needle in ['SCCACHE_GHA_ENABLED: ${{ needs.resolve-source.outputs.sccache_gha_enabled }}', 'SCCACHE_BASEDIRS:',
                   'SCCACHE_DIR:', 'SCCACHE_LOCAL_RW_MODE: READ_WRITE', 'SCCACHE_CACHE_SCOPE:',
                   'SCCACHE_IGNORE_SERVER_IO_ERROR: "1"', 'perastage-ci-debug-v1-', '--zero-stats',
                   '--show-stats --stats-format json', 'write_sccache_summary.py', '--expected-launcher',
                   'write_cmake_compiler_cache_init.py', ' -C ']:
        assert needle in text, f'{platform} Debug sccache policy is missing {needle}'
    configure_name = {'linux': 'Configure Debug tests', 'windows': 'Configure Windows Debug tests', 'macos': 'Configure macOS Debug tests'}[platform]
    assert text.index('Install vcpkg packages') < text.index('Set up sccache') < text.index(configure_name), f'{platform} must install dependencies before starting sccache'
    assert 'SCCACHE_GHA_ENABLED' in text[text.index('Define '):text.index('Set up sccache')], f'{platform} must gate the persistent namespace on GHA enablement'
assert 'pull_request_target:' not in ci
assert 'SCCACHE_GHA_RW_MODE' not in ci and 'mode=READ_ONLY' not in ci and 'mode=READ_WRITE' not in ci
assert 'resolve_sccache_scope.py' in ci and "--event '${{ github.event_name }}'" in ci and "--github-ref '${{ github.ref }}'" in ci
assert '--source-sha "$sha"' in ci and '--trusted-main-sha "$trusted_main_sha"' in ci
assert 'git rev-parse refs/remotes/origin/main' in ci
assert '--policy-default-cmp0141 NEW' in windows and '--msvc-debug-information-format Embedded' in windows
assert 'validate_msvc_compile_commands.py' in windows
assert 'cmake-windows-debug-initial-cache.cmake' in windows and '-C "$env:CI_LOG_DIR\\cmake-windows-debug-initial-cache.cmake"' in windows
assert '$sccacheProgram' not in windows and '$cLauncher' not in windows and '$cxxLauncher' not in windows
assert windows.index('Set up sccache') < windows.index('Resolve Windows sccache executable') < windows.index('Initialize Windows sccache statistics')
for needle in ['Get-Command sccache.exe -ErrorAction Stop', 'Test-Path -LiteralPath $sccacheExecutable -PathType Leaf',
               ".EndsWith('.exe', [StringComparison]::OrdinalIgnoreCase)",
               'PERASTAGE_SCCACHE_EXECUTABLE=$sccacheExecutable', '$env:GITHUB_ENV']:
    assert needle in windows, f'Windows sccache executable resolution is missing {needle}'
for operation in ['--version', '--start-server', '--zero-stats', '--expected-launcher',
                  '--show-stats', '--show-stats --stats-format json']:
    assert re.search(rf'PERASTAGE_SCCACHE_EXECUTABLE[^\n]*{re.escape(operation)}|{re.escape(operation)}[^\n]*PERASTAGE_SCCACHE_EXECUTABLE', windows), f'Windows must use the resolved executable for {operation}'
assert not re.search(r'write_cmake_compiler_cache_init\.py[^\n]+\$env:SCCACHE_PATH', windows)
assert '$sccacheExecutable = $env:PERASTAGE_SCCACHE_EXECUTABLE' in windows and '--launcher "$sccacheExecutable"' in windows
assert '$env:SCCACHE_PATH --' not in windows and '--expected-launcher "$env:SCCACHE_PATH"' not in windows
assert 'write_cmake_compiler_cache_init.py --launcher "$SCCACHE_PATH"' in linux
assert 'write_cmake_compiler_cache_init.py --launcher "$SCCACHE_PATH"' in macos
configure = windows[windows.index('      - name: Configure Windows Debug tests'):windows.index('      - name: Validate Windows Debug toolchain')]
assert 'validate_cmake_toolchain.py' not in configure and 'validate_msvc_compile_commands.py' not in configure
for forbidden in ['-DCMAKE_C_COMPILER=', '-DCMAKE_CXX_COMPILER=', '-DBASH_EXECUTABLE=',
                  '-DCMAKE_POLICY_DEFAULT_CMP0141=', '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=']:
    assert forbidden not in configure, f'Windows configure must transport {forbidden} through the initial cache'
for option in ['--c-compiler', '--cxx-compiler', '--bash-executable', '--policy-default-cmp0141 NEW',
               '--msvc-debug-information-format Embedded']:
    assert option in windows, f'Windows initial cache is missing {option}'
assert windows.index('Configure Windows Debug tests') < windows.index('Validate Windows Debug toolchain and sccache launcher') < windows.index('Validate Windows Debug compile flags') < windows.index('Build Windows Debug tests')
assert 'cmake-toolchain-validation-windows-debug.log' in windows and 'msvc-compile-flags-windows-debug.log' in windows
assert 'build-windows-debug/compile_commands.json' in windows, 'Windows failure diagnostics must retain the compile database'
assert '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON' in macos and 'macOS Debug compile_commands.json was not generated' in macos
for metric in ['Cache writes', 'Cache read errors', 'Cache write errors', 'Requests executed', 'Compilation failures']:
    assert metric in Path('.github/scripts/write_sccache_summary.py').read_text(), f'sccache summary must report {metric}'
assert 'SCCACHE_RECACHE' not in ci and 'ACTIONS_RUNTIME_TOKEN' not in ci and 'ACTIONS_RESULTS_URL' not in ci
for path in WORKFLOWS.glob('*.yml'):
    if path.name != 'ci-tests.yml':
        assert 'sccache-action' not in path.read_text(), f'{path.name} must remain outside PR 3A sccache scope'

builders = ['windows-installer.yml','linux-installer.yml','macos-installer.yml','macos-15-manual-installer.yml','arch-package.yml']
for name in builders:
    text = (WORKFLOWS / name).read_text()
    assert 'workflow_call:' in text and 'workflow_dispatch:' in text, f'{name} must remain reusable and manual'
    assert "ref: ${{ inputs.source_ref != '' && inputs.source_ref || github.ref }}" in text, f'{name} must checkout source_ref'
    assert 'PERASTAGE_REQUIRE_SECURE_CREDENTIAL_STORE=ON' in text, f'{name} must require secure store'
    assert 'PERASTAGE_ENABLE_COMPILER_CACHE=OFF' in text, f'{name} must disable uncontrolled compiler cache'
    assert '-DBUILD_TESTING=ON' not in text, f'{name} must not configure tests'
    assert 'release-gate' not in text, f'{name} must not run release-gate tests'
for name in ['linux-installer.yml','macos-installer.yml','macos-15-manual-installer.yml','windows-installer.yml']:
    text = (WORKFLOWS / name).read_text()
    assert 'CMAKE_BUILD_TYPE=Release' in text, f'{name} must be Release'
    assert '-DBUILD_TESTING=OFF' in text, f'{name} must disable tests'


macos_symbol_uploads = {
    'macos-15-manual-installer.yml': ('Perastage-macos15-symbols', 'out/symbols/macos15'),
    'macos-installer.yml': ('Perastage-macos26-symbols', 'out/symbols/macos26'),
}
for name, (artifact_name, parent_path) in macos_symbol_uploads.items():
    text = (WORKFLOWS / name).read_text()
    pattern = rf'name: {re.escape(artifact_name)}\s+path: {re.escape(parent_path)}\s+if-no-files-found: error'
    assert re.search(pattern, text), f'{name} must upload the parent dSYM symbol directory with if-no-files-found: error'
    assert f'path: {parent_path}/Perastage.dSYM' not in text, f'{name} must not upload the dSYM bundle as the artifact root'

main_patch = (WORKFLOWS / 'main-patch-test-build.yml').read_text()
assert 'name: Main Patch Release Artifacts' in main_patch
assert main_patch.count('uses: ./.github/workflows/windows-installer.yml') == 1
assert main_patch.count('uses: ./.github/workflows/linux-installer.yml') == 1
assert main_patch.count('uses: ./.github/workflows/macos-installer.yml') == 1
assert 'macos-15-manual-installer.yml' not in main_patch and 'arch-package.yml' not in main_patch and 'ci-tests.yml' not in main_patch
assert re.search(r'windows-installer:[\s\S]+needs: bump-version', main_patch)
assert re.search(r'linux-installer:[\s\S]+needs: bump-version', main_patch)
assert re.search(r'macos-installer:[\s\S]+needs: bump-version', main_patch)

compat = (WORKFLOWS / 'compatibility-builds.yml').read_text()
assert 'name: Weekly Compatibility Packages' in compat and 'schedule:' in compat
effective_compat_ref = "${{ inputs.source_ref != '' && inputs.source_ref || github.ref }}"
assert f'ref: {effective_compat_ref}' in compat, 'compatibility runs must prefer source_ref and otherwise use the selected workflow ref'
assert "group: compatibility-packages-${{ inputs.source_ref || github.ref }}" in compat, 'compatibility concurrency must distinguish selected workflow refs'
assert "inputs.source_ref || 'main'" not in compat and "inputs.source_ref || \"main\"" not in compat, 'compatibility runs must not silently identify an omitted source_ref as main'
assert "inputs.source_ref || github.ref" in compat, 'explicit compatibility source_ref must take precedence over github.ref'
assert 'source_sha=$(git rev-parse HEAD)' in compat, 'compatibility source must resolve once to an exact SHA'
assert compat.count('source_ref: ${{ needs.resolve-source.outputs.source_sha }}') == 2, 'both compatibility builders must consume the exact resolved SHA'
assert f'Requested ref: {effective_compat_ref}' in compat and 'Source SHA: ${{ needs.resolve-source.outputs.source_sha }}' in compat, 'compatibility summary must identify the requested ref and resolved SHA'
assert compat.count('uses: ./.github/workflows/macos-15-manual-installer.yml') == 1
assert compat.count('uses: ./.github/workflows/arch-package.yml') == 1
assert 'windows-installer.yml' not in compat and 'linux-installer.yml' not in compat and 'macos-installer.yml' not in compat
assert 'git commit' not in compat and 'git push origin HEAD:main' not in compat and 'printf' not in compat, 'compatibility workflow must not mutate VERSION'

minor = (WORKFLOWS / 'minor-draft-release.yml').read_text()
for builder in ['windows-installer.yml','linux-installer.yml','macos-15-manual-installer.yml','macos-installer.yml','arch-package.yml']:
    assert builder in minor, f'minor release must require {builder}'
assert 'uses: ./.github/workflows/ci-tests.yml' not in minor, 'minor package creation must not depend on Debug CI'
assert re.search(r'stage-release-commit:[\s\S]+needs: resolve-release', minor), 'stage-release-commit must depend only on release metadata resolution'
assert 'validate-release-assets' in minor and 'publish-release' in minor

# Skipping staging on a dry run must skip every builder and publication job.
minor_jobs = dict(re.findall(r'^  ([a-z0-9-]+):\n(.*?)(?=^  [a-z0-9-]+:|\Z)', minor, re.M | re.S))
assert "if: ${{ needs.resolve-release.outputs.dry_run != 'true' }}" in minor_jobs['stage-release-commit']
assert "if: ${{ needs.resolve-release.outputs.dry_run == 'true' }}" in minor_jobs['dry-run-summary']
for name, job in minor_jobs.items():
    if name in ('resolve-release', 'dry-run-summary', 'cleanup-temp-ref'):
        continue
    if name != 'stage-release-commit':
        assert re.search(r'^    needs: .*stage-release-commit', job, re.M), name
        assert not re.search(r'^    if:', job, re.M), f'{name} must retain the default success dependency gate'
for name in ('resolve-release', 'dry-run-summary'):
    job = minor_jobs[name]
    assert 'uses: ./.github/workflows/' not in job
    assert not re.search(r'git (commit|push|tag)\b|gh release|build_msix|build\.ps1', job)
assert 'node tools/docs/build_static_docs.cjs --check' in minor_jobs['resolve-release']
windows_release = minor_jobs['windows-installer']
assert 'uses: ./.github/workflows/windows-installer.yml' in windows_release
assert '      source_ref: ${{ needs.stage-release-commit.outputs.release_sha }}' in windows_release
assert '      build_msix: true' in windows_release, 'official MINOR releases must explicitly build the Store MSIX'

assert 'python3 .github/scripts/assemble_debug_symbols.py' in minor
assert 'validate_final_release_assets.py' in minor and 'release-provenance.json' in minor
assert 'symbol-files.txt' not in minor, 'final symbol archive must not be a path list only'
assert re.search(r'publish-release:[\s\S]+needs: \[resolve-release, stage-release-commit, validate-release-assets\]', minor)
assert minor.find('git tag -a') > minor.find('validate-release-assets'), 'final tag must be created after asset validation'
assert 'git push --atomic origin' in minor, 'normal publication must use atomic branch and tag push'
assert '"${RELEASE_SHA}:refs/heads/main"' in minor and '"refs/tags/${NEW_TAG}:refs/tags/${NEW_TAG}"' in minor
assert 'git push origin "$RELEASE_SHA":main' not in minor, 'normal publication must not push main before tagging'
assert 'git config user.name "github-actions[bot]"' in minor and minor.find('git config user.name "github-actions[bot]"', minor.find('publish-release:')) < minor.find('git tag -a', minor.find('publish-release:'))
assert 'refs/tags/${NEW_TAG}^{commit}' in minor, 'annotated tags must be compared by peeled commit target'
assert 'Unsupported publication state' in minor and 'Git publication is already complete' in minor
assert 'TEMP_REF="refs/heads/automation/release-${NEW_TAG}-${GITHUB_RUN_ID}"' in minor, 'minor release temp ref must be fully qualified under refs/heads/automation/release-'
assert 'TEMP_REF="automation/release-' not in minor, 'minor release must not use a short temporary branch name'
assert re.search(r'echo\s+"Creating temporary release ref:\s+\$\{TEMP_REF\}"', minor), 'staging must log the exact temporary ref before push'
assert re.search(r'git\s+push\s+origin\s+"HEAD:\$\{TEMP_REF\}"', minor), 'staging must push detached HEAD with an explicit fully qualified refspec'
assert 'git push origin HEAD:"$TEMP_REF"' not in minor, 'staging must not use the old ambiguous short destination syntax'
assert re.search(r'git\s+push\s+origin\s+":\$\{TEMP_REF\}"', minor), 'successful publication must delete the exact temporary refspec'
assert 'git push origin --delete "$TEMP_REF"' not in minor, 'minor release must not delete temporary refs through short-name guessing'
cleanup = minor[minor.index('  cleanup-temp-ref:'):]
assert 'if: ${{ always() && needs.resolve-release.outputs.dry_run != \'true\' }}' in cleanup
assert 'actions/checkout@d23441a48e516b6c34aea4fa41551a30e30af803' in cleanup
assert re.search(r'git\s+ls-remote\s+--exit-code\s+origin\s+"\$\{TEMP_REF\}"', cleanup), 'fallback cleanup must check the exact fully qualified temporary ref'
assert re.search(r'git\s+push\s+origin\s+":\$\{TEMP_REF\}"', cleanup), 'fallback cleanup must delete the exact temporary refspec'
assert not re.search(r'automation/\*|refs/heads/automation/\*|for\s+.+automation|git\s+branch\s+-r[\s\S]+automation', cleanup), 'fallback cleanup must not enumerate or wildcard-delete automation branches'
assert 'git push origin --delete "$TEMP_REF" || true' not in cleanup


recover = (WORKFLOWS / 'recover-minor-release.yml').read_text()
assert 'name: Recover Validated Minor Release' in recover
assert 'workflow_dispatch:' in recover and 'source_run_id:' in recover and 'dry_run:' in recover
assert 'contents: write' in recover and 'actions: read' in recover
assert 'perastage-minor-release-recovery' in recover
assert 'c857665b99aacf9f466edd4416584dfb56ac1a1f' in recover and 'default: 1.5.0' in recover
assert 'git fetch origin "$RELEASE_SHA"' in recover, 'recovery must fetch the exact supplied SHA'
assert 'git show "${RELEASE_SHA}:VERSION"' in recover, 'recovery must read VERSION from the exact supplied commit'
assert 'git merge-base --is-ancestor "$RELEASE_SHA" origin/main' in recover
assert 'git push --atomic' not in recover and 'refs/heads/main' not in recover and ':main' not in recover, 'recovery must never update main'
assert 'Perastage-validated-release-assets' in recover and 'gh run download "$SOURCE_RUN_ID" --name Perastage-validated-release-assets' in recover
assert 'validate_final_release_assets.py' in recover and '--validate-provenance' in recover
assert 'if [ "$DRY_RUN" = true ]; then' in recover
assert recover.find('if [ "$DRY_RUN" = true ]; then') < recover.find('git tag -a "$TAG"'), 'dry run must exit before writes'
assert 'git config user.name "github-actions[bot]"' in recover and recover.find('git config user.name "github-actions[bot]"') < recover.find('git tag -a "$TAG"')
assert 'gh release view "$TAG"' in recover and 'gh release upload "$TAG" "${public_assets[@]}" --clobber' in recover

contract = json.loads(Path('.github/release-artifact-contract.json').read_text())
patterns = contract['packages']
for pattern in patterns.values():
    assert pattern in minor, f'collector is missing package pattern {pattern}'
for artifact in contract['artifacts'].values():
    found = any(artifact in (WORKFLOWS / name).read_text() for name in builders) or artifact in minor
    assert found, f'artifact contract name is not produced or consumed: {artifact}'


# Release localization checks must share the canonical registry/manual validator.
for name in ('windows-installer.yml', 'macos-installer.yml',
             'macos-15-manual-installer.yml', 'linux-installer.yml', 'arch-package.yml'):
    assert 'packaging/verify_localization.py' in all_workflows[name], name
    assert 'for lang in es zh_CN' not in all_workflows[name], name
assert 'packaging/verify_localization.py' in Path('packaging/arch/PKGBUILD').read_text()

assert 'cp -a "$STAGE_DIR/help" "$APPDIR/usr/bin/"' in all_workflows['linux-installer.yml']
assert '--asset-root "squashfs-root/usr/bin"' in all_workflows['linux-installer.yml']
print('OK: GitHub Actions architecture policies are enforced.')
