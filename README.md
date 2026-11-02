# MindCanvas · 灵感白板

用便签、图片与连线，把零散的想法整理成一张可以自由探索的地图。**Qt Widgets / C++11 / qmake，本地优先，不需要账号，不上传内容。**

![MindCanvas 主界面](docs/images/mindcanvas.png)

## 立即运行

### 在这台电脑上

双击项目根目录的 **`Run-MindCanvas.cmd`**。如果还没有编译，它会先调用构建脚本。已构建的程序位于：

```text
build-mindcanvas/release/MindCanvas.exe
```

启动脚本会为当前进程加入 Qt / MinGW 的 DLL 路径，不修改系统环境变量。不要只把这个 exe 复制到其他电脑：Qt 动态库也必须一起部署。

### 在 Qt Creator 中

1. 打开 `test.pro`。
2. 选择 **Desktop Qt 5.12.12 MinGW 64-bit** Kit（已实际验证）。
3. 运行 qmake、构建并启动。

项目沿用原来的 qmake 工程。界面改为 C++ 布局与 QPainter 绘制，旧 `MainWindow.ui` 保留但不再参与构建。其他 Qt 版本、MSVC、Linux/macOS 尚未验证。

## 可以做什么

- **自由画布**：深色点阵背景；滚轮缩放；手掌工具、空格或中键平移；框选、多选拖动；缩略导航；适应全部内容。
- **灵感便签**：双击创建与编辑；标题、正文、标签；五种柔和配色；支持中文与多行文本。
- **视觉参考**：导入或拖入图片；粘贴剪贴板图片；图片嵌入白板文件，不依赖原图片路径。
- **想法关联**：依次点选两张卡片建立有方向的曲线连接；移动卡片时连接自动跟随。
- **快速整理**：按标题、正文、标签搜索；Enter 循环定位结果；复制卡片时一起复制内部连接。
- **可撤销操作**：便签编辑、移动、连接、删除、重命名等最多保留 120 步撤销历史。
- **本地保存**：`.mindcanvas` 文件；另存为；最近打开；自动保存与恢复副本；完整画布 PNG 导出。
- **内置示例**：首次启动展示可编辑的灵感白板。右上角 `…` 菜单可重新打开示例或新建空白板。

长便签在画布上显示摘要，**双击可查看与编辑完整内容**。画布本身不做富文本排版。

## 快捷键

| 操作 | 快捷键 |
|---|---|
| 选择 / 平移 / 连接 | `V` / `H` / `C` |
| 添加便签 / 编辑选中卡片 | `N` / `Enter` |
| 临时平移 | `空格 + 拖动` 或鼠标中键 |
| 缩放 | 滚轮，或 `Ctrl++` / `Ctrl+-` |
| 适应全部 / 100% | `F` / `Ctrl+0` |
| 多选 / 全选 | `Ctrl+点击`、框选 / `Ctrl+A` |
| 复制 / 删除 | `Ctrl+D` / `Delete` |
| 撤销 / 重做 | `Ctrl+Z` / `Ctrl+Shift+Z`（也支持 `Ctrl+Y`） |
| 搜索 / 退出连接 | `Ctrl+F` / `Esc` |
| 导入图片 / 粘贴内容 | `Ctrl+I` / `Ctrl+V` |
| 新建 / 打开 | `Ctrl+N` / `Ctrl+O` |
| 保存 / 另存为 | `Ctrl+S` / `Ctrl+Shift+S` |
| 导出 PNG / 操作指南 | `Ctrl+E` / `F1` |

单字母画布快捷键仅在画布获得焦点时生效，不会抢走编辑框中的文字输入。

## 自动保存与数据安全

- 编辑停顿 **1.5 秒**后保存；连续操作时最多等待 **10 秒**。
- 已命名白板自动写回原文件。未命名白板仅写恢复副本，**首次仍需 `Ctrl+S` 选择文件位置**。
- 恢复目录使用 Qt 的 `AppLocalDataLocation`，本机通常为 `%LOCALAPPDATA%\MindCanvas\MindCanvas`。恢复文件名为 `recovery.mindcanvas`。
- 异常退出后，再次启动会询问是否恢复。正常关闭、新建、打开其他文件前，会询问尚未保存的修改。
- 保存使用 `QSaveFile` 原子替换；读取先验证完整数据，损坏文件不会替换当前白板。
- 原文件在外部修改或移走时，不自动覆盖；保留恢复副本，手动保存时可另存为。
- 多个窗口同时启动时，只有获得会话锁的窗口管理自动恢复；其他窗口明确提示手动保存。
- 自动保存不是历史版本备份。重要白板可以用“另存为”保留快照。

### 当前容量边界

- 1000 张卡片、3000 条连接；虚拟画布坐标在 ±48000 以内。
- 单便签正文 20000 字、标题 200 字、标签 40 字。
- 单次导入最多 20 张图片；单文件不超过 20 MB；原图最大边 8192 像素且不超过 3200 万像素。
- 存档图片长边缩至 1600 像素；白板图片合计最多 4800 万像素。
- 白板文件最大 50 MB；PNG 导出长边不超过 4096 像素。

## 构建与测试

本机已验证环境：**Windows 11 / Qt 5.12.12 / MinGW 7.3.0 64-bit**。使用 CMD 或 PowerShell：

```bat
scripts\build.cmd
scripts\build.cmd test
```

脚本默认使用本机已安装路径：

```text
QT_HOME=D:\QtCreator\5.12.12\mingw73_64
MINGW_HOME=D:\QtCreator\Tools\mingw730_64
```

其他电脑可以先设置 `QT_HOME` / `MINGW_HOME`，或直接使用 Qt Creator 的 Kit。脚本只修改子进程环境。

`test` 参数会编译并运行 Qt Test，以及实际应用的启动/截图/保存/重开/导出检查，结果写入被 Git 忽略的 `artifacts/`：

```text
artifacts/qt-tests-windows.txt
artifacts/smoke-windows/smoke-result.json
artifacts/smoke-windows/mindcanvas-window.png
artifacts/ui/empty-window.png
artifacts/ui/note-editor.png
```

开发辅助参数：

```bat
Run-MindCanvas.cmd --no-session
Run-MindCanvas.cmd "D:\notes\ideas.mindcanvas"
build-mindcanvas\release\MindCanvas.exe --smoke-test "D:\temp\mindcanvas-check"
```

直接运行 exe 时需要 Qt DLL 在进程 PATH 中。`--no-session` 不读写个人设置、恢复副本，适合测试；`--smoke-test` 会在指定目录生成示例与检查产物后退出。

**验证结果：50 项 Qt Test 结果通过，0 失败、0 跳过；原生 Windows 启动检查通过。** 详情见 [验证说明](docs/TESTING.md)。

## 代码结构

```text
main.cpp                  应用入口、启动参数与独立启动检查
MainWindow.cpp            工作台布局、状态与内容导航
MainWindowActions.cpp     文件操作、自动保存、恢复、快捷键与帮助
BoardDocument.*           数据模型、120 步撤销、示例白板
BoardStorage.cpp          JSON 格式验证、图片嵌入、原子文件读写
CanvasView.*              画布、卡片绘制、连接、交互、缩略导航
NodeEditor.*              卡片编辑对话框
UiTheme.*                 配色、控件样式、程序与工具图标
tests/                    模型、文件安全与真实 Qt 控件交互测试
scripts/build.cmd         本机构建与验证脚本
```

## 跟着 Git 看开发过程

开发全部位于 **`feature/mindcanvas`** 分支，原始 `master` 分支保留，不推送远程、不改写已有提交。

```bash
git log --oneline --graph --decorate --all
git show --stat 3c2f6ce
git show --stat ccd9bb0
git show --stat dce031b
git diff master...feature/mindcanvas --stat
```

1. `3c2f6ce`：先记录产品目标、分阶段计划与版本管理规则。
2. `ccd9bb0`：实现数据模型、持久化和可交互画布，并编译通过。
3. `dce031b`：接入完整工作台、编辑器、文件操作和自动恢复。
4. 最后的 `test:` 提交：补齐回归测试、启动/构建脚本、截图、使用说明和验证记录。

详细过程与阅读路线见 [开发日志与 Git 导览](docs/DEVELOPMENT.md)。`test.pro.user` 是原工程已跟踪的个人 Qt Creator 设置；开发不擅自重置或提交它的自动变化。
