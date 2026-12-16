# FOS Debug Button

一个只服务于当前 FOS 工作区的本地 VS Code 扩展。

它在底部状态栏添加 `$(bug) FOS: Launch` 按钮，点击后直接启动 `.vscode/launch.json` 中的：

```text
FOS: QEMU + GDB
```

## 安装

源码位于官方约定的本地工作区扩展目录：

```text
.vscode/extensions/fos-debug-button/
```

打开 VS Code/code-server 的扩展视图，在 **Workspace Recommendations** 中找到 `local.fos-debug-button`，点击 **Install**。安装只对当前工作区生效。

如果按钮没有立即出现，执行一次：

```text
Developer: Reload Window
```

### 手动安装备用方案

如果当前 code-server 版本没有显示本地工作区扩展推荐，可以在仓库根目录执行：

```bash
EXT_DIR="$HOME/.local/share/code-server/extensions/local.fos-debug-button-0.0.1"
mkdir -p "$EXT_DIR"
cp .vscode/extensions/fos-debug-button/package.json \
   .vscode/extensions/fos-debug-button/extension.js \
   "$EXT_DIR/"
```

然后执行 `Developer: Reload Window`。

## 开发

修改 `.vscode/extensions/fos-debug-button/extension.js` 后，执行 `Developer: Reload Window` 即可重新加载。扩展宿主不会热更新源码。

## 说明

- 该扩展不参与内核构建。
- 构建仍然由 CMake + Ninja 完成。
- QEMU 启动仍然由 `QEMU: DEBUG` 任务完成。
- 扩展只负责“一次点击启动调试配置”，不改变 `launch.json` 的行为。
