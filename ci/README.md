# GitHub 云端构建

本仓库的 GitHub Actions 用 Android NDK r28c 在 Ubuntu runner 上构建，并在推送版本 tag 时发布 Release。
`ci/prepare.sh` 会把仓库复制到 `.ci-ws/_work/<mod>`，并还原构建脚本期望的 `.tools` 工作区：

- preloader SDK（`LiteLDev/preloader-android`，Apache-2.0）与 launcher 的 `libpreloader-1.5.16.so` 链接桩；
- `plui`（GPL-3.0，仅部分 mod 编译时使用）；
- NDK r28c 的 aarch64 builtins/unwind 兼容目录。

Vendored 文件放在 `ci/vendor/`，仅用于构建，不改变 mod 源码。推送 `v*` tag 会触发
`Build and Release` 工作流，Release 资产包含 `.levipack`、源码 zip 与 `SHA256SUMS.txt`。
