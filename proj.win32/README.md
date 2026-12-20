# proj.win32 —— VS 解决方案

`PDFinal.sln` 包含 4 个工程：`core`、`net`、`tests`、`game`。平台固定 **Win32**，配置为 Debug / Release；`PDFinal.sln` 的两种配置都会构建这四个工程，所以完整的解决方案构建必须先准备好 cocos2d-x 3.17.2 引擎。

完整的环境准备、引擎构建、测试与运行步骤见 [根 README](../README.md)；引擎本身的获取和编译见 [third_party/README.md](../third_party/README.md)。

在 Visual Studio 开发人员 PowerShell 中，从仓库根目录运行：

```powershell
$env:COCOS2DX_ROOT = "$PWD\third_party\cocos2d-x-3.17.2"
msbuild .\proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
msbuild .\proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Release /p:Platform=Win32
```

不设 `COCOS2DX_ROOT` 时，`game.vcxproj` 默认使用 `third_party\cocos2d-x-3.17.2`。如果引擎在别处、或机器上还没编出引擎，请看根 README；只验证规则和协议时，可绕开 `game` 单独构建测试工程，它不依赖引擎：

```powershell
msbuild .\proj.win32\tests.vcxproj /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
```

## 工程一览

| 工程 | 类型 | 源目录 | 依赖 | 链接什么 |
|---|---|---|---|---|
| `core` | 静态库 | `../core/src` | 无 | 无第三方库 |
| `net` | 静态库 | `../net` | `core` | `Ws2_32.lib` |
| `tests` | 控制台应用程序 | `../tests` | `core`、`net` | `core.lib`、`net.lib`、`Ws2_32.lib` |
| `game` | Windows 应用程序 | `../game/Classes` | `core`、`net` | `core.lib`、`net.lib`、`libcocos2d`、`Ws2_32.lib` |

**构建顺序：`core` → `net` → `tests` / `game`。** `tests` 不依赖 `game`，因此没装引擎的机器仍能编、能跑规则和协议用例；`game` 必须等引擎的 Debug/Release 库齐备。各工程在 `PDFinal.sln` 里的 Debug、Release 都已启用 Build。

## 输出与公共设置

- 输出目录：`bin\$(Configuration)\`，即 `bin\Debug\`、`bin\Release\`。会生成 `core.lib`、`net.lib`、`tests.exe`、`game.exe`。`game` 的构建后步骤把引擎 DLL 和 `../game/Resources` 拷到对应输出目录的旁边；不要只搬 `game.exe` 就运行。
- 配置为 `Debug|Win32` / `Release|Win32`。引擎只有 Win32 产物，不要切 x64。
- 工具集 `v145`，Windows SDK `10.0.26100.0`；C++17（`/std:c++17`）、`/utf-8`、`/W4`。中文源码不加 `/utf-8` 会报 `C2001`。
- `tests` 与 `core`、`net` 的包含目录只指向仓库内的公共头和 `net/`；`game` 另外按需包含 `$(COCOS2DX_ROOT)` 下的 cocos2d 头并配置库目录。引擎路径走 `COCOS2DX_ROOT`，不要写死本机绝对路径。
- `game` 通过 `<ProjectReference>` 引用 `core`、`net`，干净工作树里直接构建 `game.vcxproj` 也会先带上两个依赖工程。
- 修改 `.vcxproj` 时保持 UTF-8 无 BOM，避免工具把中文注释或路径写坏。

## 常见反馈

- `MSB8020` / `MSB8036`：引擎旧工程需要显式传 `/p:PlatformToolset=v145` 和 `/p:WindowsTargetPlatformVersion=10.0`，见 [third_party/README.md](../third_party/README.md)。
- 找不到 `libcocos2d.lib` 或 `cocos2d.h`：引擎目录或 `COCOS2DX_ROOT` 不对，或 Debug/Release 的引擎库还没编。先按 third_party README 编引擎，再回来构建整个解决方案。
- 只改了 `core` 想快速回归：直接编 `tests.vcxproj`，不需要先编 `game`。

工程结构与依赖关系见 [../docs/01_接口约定.md](../docs/01_接口约定.md) §1、§11 及 [../docs/diagrams/01_分层依赖.png](../docs/diagrams/01_分层依赖.png)。
