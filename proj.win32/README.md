# proj.win32 —— VS 解决方案

三个工程共用一个 `.sln`（**待提交**）。平台固定 **Win32**，配置 Debug / Release，与已编好的引擎产物（`build/Debug.win32/libcocos2d.lib`）保持一致。

| 工程 | 类型 | 源目录 | 依赖 |
|---|---|---|---|
| `core` | 静态库 | `../core/src` | 无 |
| `tests` | 控制台应用程序 | `../tests` | `core` |
| `game` | 应用程序（Windows） | `../game/Classes` | `core` + `libcocos2d` |

## 公共设置

- C++17（`/std:c++17`）、`/utf-8`、`/W4`。中文注释不加 `/utf-8` 会报 `C2001`。
- 附加包含目录：`../core/include`；`game` 另加引擎的 `cocos/`、`cocos/2d`、`cocos/audio` 等（按用到的模块加，不要整棵加进去）。
- `game` 的库目录：`../third_party/cocos2d-x-3.17.2/build/Debug.win32`（Release 换成 `Release.win32`）。
- 输出目录：`bin\$(Configuration)\`；`game` 另把 `../game/Resources` 拷到 `bin\$(Configuration)\Resources`。
- 引擎路径走环境变量 `COCOS2DX_ROOT`，**不写死绝对路径**（换机器就崩）。

## 建工程的顺序

1. 新建空解决方案 `PDFinal.sln`。
2. 加 `core`（静态库），先保证单独编过——它不该依赖任何引擎头。
3. 加 `tests`（控制台），引用 `core`，跑通一个空 `main`。
4. 加 `game`，从 `templates/` 或 hello 工程复制 `AppDelegate`、`main.cpp`、`game.rc`，再配好引擎路径。
5. 设 `game` 为启动项目。

## 注意

- 不要用 `/t:libcocos2d` 编整个引擎 sln（会 `MSB4057`），要按 `.vcxproj` 单独编。
- 引擎产物目录名里带 `win32` 是引擎决定的，不是笔误。
- 改 `.vcxproj` 时用 UTF-8 无 BOM 的纯 ASCII 注释，避免 PowerShell 写坏文件（曾经踩过）。

工程结构与依赖关系见 [../docs/01_接口约定.md](../docs/01_接口约定.md) §11。
