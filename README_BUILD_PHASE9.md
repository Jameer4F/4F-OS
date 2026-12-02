# 4F OS — Phase 9: Reproducible Firmware Build Setup

## What changed

- Added a GitHub Actions workflow at `.github/workflows/firmware-build.yml`.
- The workflow installs PlatformIO, compiles the `t-embed-cc1101-plus` environment, and publishes the resulting `firmware.bin` as a build artifact.
- Added `scripts/build_firmware.sh` for a local build using the same PlatformIO environment.
- Kept the firmware source and existing utility scope unchanged.

## Local build

From the project root:

```bash
python -m pip install --upgrade platformio
./scripts/build_firmware.sh
```

Equivalent direct command:

```bash
pio run -e t-embed-cc1101-plus
```

## Hosted build

Place the project in a GitHub repository and push it. The workflow runs on pushes, pull requests, and manual dispatch. On success, download the `4f-os-firmware-esp32s3` artifact from the workflow run.

## Validation status

The workflow and local build script are present and were checked for expected commands and paths. This environment has no PlatformIO executable and cannot resolve external package hosts, so the actual compiler has not run here. No `.bin` firmware is included or claimed. The hosted workflow must complete successfully before calling this a compiled firmware build.

Physical board testing remains pending.
