# 20261224 · 战斗内容修改

## 问
本次PR具体需要修改的部分有哪些？

## AI回答
本次PR不需要具体修改代码，将远程main融入当前分支，对应修改数值表，重新测试。

## 采纳
先将远程main合入当前分支，修改数值表 N76 对应栏目，重新测试并补充 AI 日志

## 落地
### 1 将远程main合入分支
在VS Code终端执行
```markdown
git fetch origin
git switch feat/v02-content-adventure
git status -sb
git merge origin/main
````

### 2 修改 03_数值表.csv N76 内容
修改后
```markdown
"N76","E 遗物","联机遗物配置","开局携带初始遗物，宝箱各自三选一或跳过","每人初始1件，宝箱最多加1件","每人初始1件，宝箱最多加1件","已定","docs/08 D1： 联机七节点流程，C2 宝箱各自三选一或跳过"
````

### 3 重新编译测试
执行
```markdown
msbuild .\proj.win32\PDFinal.sln /p:Configuration=Debug /p:Platform=Win32

.\bin\Debug\tests.exe
````

输出
```markdown
Tests: 132 run, 0 placeholders, 20180 checks, 0 failed checks
````

执行
```markdown
.\tests\run_lan_smoke.ps1 -Scenario Handshake
.\tests\run_lan_smoke.ps1 -Scenario Battle
.\tests\run_lan_smoke.ps1 -Scenario Disconnect
````

输出
```markdown
LAN smoke passed.
Matched 9 serialized snapshots.
result=victory steps=8 events=48
disconnected
````
