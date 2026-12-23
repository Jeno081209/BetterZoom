# GitHub cloud build

`Build and Release` runs on GitHub Actions with Android NDK r28c.

`ci/prepare.sh` creates a compatibility sysroot and `ci/ndk-env.sh` for the
vendored NDK compiler. `ci/build.sh` runs `build.sh`, then
`scripts/package_levipack.py` to produce `release/BetterZoom_v<version>.levipack`.
Pushing a tag matching `BetterZoom*` or `v*` publishes a Release with the
`.levipack`, source zip and `SHA256SUMS.txt`.

The repository vendors `lib/libpreloader-1.5.16.so` from LiteLDev LeviLaunchroid
and the SDK headers from LiteLDev preloader-android; see `THIRD_PARTY_NOTICES.md`.
