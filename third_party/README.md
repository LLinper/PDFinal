# third_party —— 第三方依赖

课程要求：**第三方源码放单独目录，并注明许可证**。本文件就是那份说明。

引擎源码**不进 git**（约 800 MB / 9500+ 个文件），克隆仓库后按下面的步骤获取。

## 1. 清单

| 组件 | 版本 | 来源 | 许可证 | 是否进 git |
|---|---|---|---|---|
| cocos2d-x 引擎源码 | **3.17.2** | <https://github.com/cocos2d/cocos2d-x>（tag `cocos2d-x-3.17.2`） | MIT，见 `cocos2d-x-3.17.2/licenses/LICENSE_cocos2d-x.txt` | ❌ |
| cocos2d-x 第三方预编译库 | **v3-deps-158** | <https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin> | 各库自带，汇总在 `licenses/` | ❌ |

引擎自带 `licenses/` 目录里有全部依赖的许可证原文（zlib、curl、libpng、libjpeg、libtiff、box2d、chipmunk、spine、ogg / vorbis 等 30 余份）。**提交作业时把该目录随源码一起交**，即满足"注明许可证"的要求。

## 2. 获取

用官方发布的**完整包**（源码 + `external/` 预编译库一体），不要只下源码——只下源码的话 `external/` 是空的，编到一半会缺 `glew32.lib`、`libzlib.lib`、`libcurl.lib`。

```text
1. 下载 cocos2d-x 3.17.2 完整包（含 external 依赖），解压到任意目录
2. 整目录复制为本仓库的 third_party/cocos2d-x-3.17.2
```

装完后的结构：

```text
third_party/
├─ README.md                  ← 本文件（进 git）
└─ cocos2d-x-3.17.2/          ← 引擎（不进 git）
   ├─ build/cocos2d-win32.sln
   ├─ cocos/                  ← 引擎源码
   ├─ external/               ← 第三方预编译库
   ├─ templates/              ← 工程模板
   └─ licenses/               ← 全部许可证（33 份）
```

## 3. 判断"装全了"的三个硬指标

| 文件 | 缺了会怎样 |
|---|---|
| `external/win32-specific/gles/prebuilt/glew32.lib` | 报 `glCreateShader` 未定义 |
| `external/win32-specific/zlib/prebuilt/libzlib.lib` | 报 `inflate` / `deflate` 未定义 |
| `external/curl/prebuilt/win32/libcurl.lib` | 报 `curl_easy_init` 未定义 |

## 4. 编译引擎（Debug 与 Release 各一次）

用引擎自带的 `build/cocos2d-win32.sln`，按 `librecast → libSpine → libcocos2d` 的顺序编。

```powershell
msbuild <engine>\external\recast\proj.win32\librecast.vcxproj `
  /p:Configuration=Debug /p:Platform=Win32 /p:PlatformToolset=v145 `
  /p:WindowsTargetPlatformVersion=10.0 /p:SolutionDir=<engine>\build\

msbuild <engine>\cocos\2d\libcocos2d.vcxproj `
  /p:Configuration=Debug /p:Platform=Win32 /p:PlatformToolset=v145 `
  /p:WindowsTargetPlatformVersion=10.0 /p:SolutionDir=<engine>\build\ `
  /p:BuildProjectReferences=false
```

| 坑 | 现象 | 原因 |
|---|---|---|
| 不传 `SolutionDir` | 产物跑到莫名其妙的位置 | 工程用 `$(SolutionDir)$(Configuration).win32\` 拼输出目录 |
| 不传 `PlatformToolset` | `MSB8020` | 工程只对 VS2013/2015/2017 设了工具集 |
| 不传 `WindowsTargetPlatformVersion` | `MSB8036` | 工程写死旧 SDK 版本 |
| 用 `/t:libcocos2d` 编整个 sln | `MSB4057` | 解决方案级目标会套到所有工程上 |

产物在 `build/Debug.win32/libcocos2d.lib`（约 6.6 MB）与 `libcocos2d.dll`。

## 5. 注意

- **提交作业时**：引擎目录不进 git，但要和源码一起打包提交（`third_party/cocos2d-x-3.17.2` 整个目录 + 其中 `licenses/`），否则"第三方源码单独目录 + 注明许可证"这一条不成立。
- **不要修改 `cocos2d-x-3.17.2/` 里的文件**。要改引擎行为，用继承或包装，放在 `core/` 或 `game/Classes/`。
- 路径**不要有中文和空格**，否则 MSBuild 的某些步骤会失败。
- 磁盘占用：引擎 + 依赖 + 中间产物约 3–5 GB。
