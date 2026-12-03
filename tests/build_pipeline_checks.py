from pathlib import Path

root = Path(__file__).resolve().parents[1]
workflow = (root / '.github/workflows/firmware-build.yml').read_text()
script = (root / 'scripts/build_firmware.sh').read_text()
readme = (root / 'README_BUILD_PHASE9.md').read_text()
checks = {
    'workflow runs PlatformIO compile': 'pio run -e t-embed-cc1101-plus' in workflow,
    'workflow installs PlatformIO': 'pip install --upgrade platformio' in workflow,
    'workflow uploads firmware binary': '.pio/build/t-embed-cc1101-plus/firmware.bin' in workflow,
    'local script checks for PlatformIO': 'command -v pio' in script,
    'local script builds correct environment': 'pio run -e t-embed-cc1101-plus' in script,
    'documentation clearly states compile not yet run': 'actual compiler has not run here' in readme,
}
for name, ok in checks.items():
    print(('PASS' if ok else 'FAIL') + ': ' + name)
print(f"\\n{sum(checks.values())}/{len(checks)} build pipeline checks passed")
if not all(checks.values()):
    raise SystemExit(1)
