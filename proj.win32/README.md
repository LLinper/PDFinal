# proj.win32 —— VS 解决方案

**当前解决方案包含 `core`、`net`、`tests`，待补 `game` 工程。** 平台固定 **Win32**，配置 Debug / Release，与引擎的 Win32 产物保持一致。

骨架由吴在 `feat/skeleton` 上搭建。`game` 等引擎产物就绪后再补第 5～6 步。

在 Visual Studio 开发者 PowerShell 中，从仓库根目录运行：

```powershell
msbuild .\proj.win32\PDFinal.sln /p:Configuration=Debug /p:Platform=Win32
.\bin\Debug\tests.exe
$LASTEXITCODE
```

构建会在 `bin\Debug\` 生成 `core.lib`、`net.lib` 和 `tests.exe`。骨架阶段 runner 应统计 7 个占位用例、0 条断言并返回 0。

| 工程 | 类型 | 源目录 | 依赖 | 链接什么 |
|---|---|---|---|---|
| `core` | 静态库 | `../core/src` | 无 | 无 |
| `net` | 静态库 | `../net` | `core` | `Ws2_32.lib` |
| `tests` | 控制台应用程序 | `../tests` | `core`、`net` | `core.lib`、`net.lib`、`Ws2_32.lib` |
| `game` | 应用程序（Windows） | `../game/Classes` | `core`、`net` | `core.lib`、`net.lib`、`libcocos2d`、`Ws2_32.lib` |

**构建顺序：`core` → `net` → `tests` / `game`。** `tests` 不依赖 `game`，所以在没装引擎的机器上也能编、能跑。

## 公共设置

- C++17（`/std:c++17`）、`/utf-8`、`/W4`。中文注释不加 `/utf-8` 会报 `C2001`。
- 附加包含目录：`../core/include`；`net` 另加 `../net`；`game` 另加 `../net`、以及引擎的 `cocos/`、`cocos/2d`、`cocos/audio` 等（按用到的模块加，不要整棵加进去）。
- `game` 的库目录：`../third_party/cocos2d-x-3.17.2/build/Debug.win32`（Release 换成 `Release.win32`）。
- 输出目录：`bin\$(Configuration)\`；`game` 另把 `../game/Resources` 拷到 `bin\$(Configuration)\Resources`。
- 引擎路径走环境变量 `COCOS2DX_ROOT`，**不写死绝对路径**（换机器就崩）。

## 建工程的顺序

第 1～4 步由**吴**做；第 5～6 步等 `third_party/` 里编出 `libcocos2d.lib` 之后再补。

1. 新建空解决方案 `PDFinal.sln`。
2. 加 `core`（静态库），先保证单独编过——它不该依赖任何引擎头。
3. 加 `net`（静态库），引用 `core`，**只链 `Ws2_32.lib`**，确认它也没 include 任何 cocos 头。
4. 加 `tests`（控制台），引用 `core`、`net`，跑通一个空 `main`。
5. 加 `game`，从 `templates/` 或 hello 工程复制 `AppDelegate`、`main.cpp`、`game.rc`，再配好引擎路径。
6. 设 `game` 为启动项目。

## 注意

- 不要用 `/t:libcocos2d` 编整个引擎 sln（会 `MSB4057`），要按 `.vcxproj` 单独编。
- 引擎产物目录名里带 `win32` 是引擎决定的，不是笔误。
- 改 `.vcxproj` 时用 UTF-8 无 BOM 的纯 ASCII 注释，避免 PowerShell 写坏文件（曾经踩过）。
- `game` 的 DLL / `Resources` / 字体要落到输出目录，**从干净目录构建**验证一次 Debug 和 Release，别只在"自己机器上已经拷过"的状态下编过。

工程结构与依赖关系见 [../docs/01_接口约定.md](../docs/01_接口约定.md) §1、§11。
