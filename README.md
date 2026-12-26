# Precision Calc · 高精度桌面计算器 v1.1.0

一个用 **C++17 + Win32 + GDI+** 编写的 Windows 桌面计算器：深色 / 亮色双主题、首次启动开始界面、可持久化设置、可切换数字分组，界面为无命令行窗口的单文件 exe，双击即可运行。计算内核使用 **Boost.Multiprecision**（`cpp_int` 任意精度整数 + 150 位 `cpp_dec_float` 高精度小数），对普通计算器会显示“无穷/错误”的大数尽量给出精确结果或 100 位有效数字的科学计数结果。

> 在线主页与下载页（VibeHub）：<https://gamesvibe.app/play/vp5ufiBg_pnvhqzdv47KV>
> 公开源码仓库（允许共创，MIT）：<https://github.com/sxvy-hub/precision-calc>

![开始界面](docs/screenshots/welcome.png)

![主界面（暗色）](docs/screenshots/main-dark.png)

![主界面（亮色 · 三位分段）](docs/screenshots/main-light.png)

![设置（亮色）](docs/screenshots/settings-light.png)

---

## 1. 直接运行

双击项目根目录的 **`PrecisionCalc.exe`** 即可（Windows 10/11 64 位 x64）。程序为 GUI 子系统、静态链接 C/C++ 运行库，不弹出命令行窗口；仅依赖 Windows 自带的 `KERNEL32 / USER32 / GDI32 / GDI+` 与系统 UCRT。无需安装 Boost、无需 C++ 编译器、无需 .NET 或 VC++ 运行库。

### 在 Windows 开始菜单中显示

项目自带开始菜单快捷方式安装脚本；**本次交付已为当前 Windows 用户安装完成**，现在即可在“开始 → 所有应用”或开始菜单搜索中看到 **Precision Calc**。

```bat
:: 当前用户（无需管理员；重复运行会覆盖同一条快捷方式）
install-start-menu.bat

:: 所有用户（需在管理员命令提示符中运行）
install-start-menu.bat -AllUsers

:: 移除当前用户的开始菜单快捷方式
uninstall-start-menu.bat
```

- 快捷方式位于 `%APPDATA%\Microsoft\Windows\Start Menu\Programs\Precision Calc.lnk`，目标为项目根目录的 `PrecisionCalc.exe`，图标取自 exe 内嵌资源。
- 开始菜单“已固定”区域不会自动添加条目；如需固定到开始屏幕或任务栏，请在“所有应用”中右键 **Precision Calc** 选择“固定到‘开始’屏幕”/“固定到任务栏”。
- 这不是 MSI 安装器：移动或删除项目目录后，快捷方式会失效；把目录放回原位或重新运行安装脚本即可。

---

## 2. v1.1.0 新增功能与问题修复

### 新增

1. **“开始”界面（首次启动引导）**
   - 同一台电脑（同一 Windows 用户配置）**首次打开程序时显示一次**，之后启动直接进入主界面。
   - 内容：简洁介绍计算器用途、三项核心能力，以及“注意事项”——明确说明精确整数/分数基于 **C++ Boost 扩展库的 `cpp_int`**，数值越大占用内存越多，实际可精确计算的规模受运行电脑内存与精确位上限限制；超限结果会改用 100 位有效数字科学计数或给出估算提示。
   - 点击 **“进入主界面 →”** 或按 `Enter` / `Space` 进入计算器。
   - 首次展示时立即写入 `first_run_done=1`；即使用户在开始页直接关闭程序，下次也不再自动弹出（可在设置中重新显示）。
2. **设置页**
   - **暗色 / 亮色主题**：完整双主题配色（背景光晕、显示区、按键、历史面板、开始页、设置页、标题栏同步切换），修改即时生效。
   - **数字显示分组**：`不分段`（默认）、`三位一段`（`1 234 567.89`）、`四位一段`（`123 4567.89`）。仅影响显示，不改变计算结果、`plain` 值或复制内容；切换时当前结果与已有历史记录同步重排。
   - **重新显示开始界面**：点击后立即回到开始界面，再次进入主界面；不会清除设置或历史记录。
   - **持久化**：主题、分组、首次启动状态保存在 `%APPDATA%\PrecisionCalc\settings.tsv`，关闭重开后保留；首次启动状态也持久化。
   - 入口：主界面显示区右上角的 **“设置”** 按钮（出错状态下也保持可用），设置页左上角“← 返回”或 `Esc` 返回。

### 修复

1. **清晰度 / 渲染锐利度**
   - 进程启用 **Per-Monitor DPI Awareness V2**（清单 + 运行时回退），优先使用显示器原生 DPI 缩放（如 150% 直接使用 1.5× 整数倍），不再为了塞进工作区而随意取一个分数缩放值。
   - 最终合成改为**逐像素 1:1 输出**（显式 `UnitPixel` 目标矩形 + `SourceCopy` + `NearestNeighbor`），消除了缓存位图经 GDI+ 二次重采样造成的整体发虚。
   - 同时支持 `WM_DPICHANGED`：跨不同 DPI 显示器拖动时重建字体、按键与背景位图，保持原生像素锐度。
2. **悬停反馈延迟**
   - 移除悬停 0.34 系数的缓动追赶；鼠标进入/离开按钮或控件的同一帧直接切换到最终悬停态，无动画延迟。
3. **按键按下反馈（鼠标 + 键盘一致）**
   - 鼠标按住与键盘输入共用同一套按下视觉：按键下沉、阴影收缩、叠加按压遮罩、边框变为高亮按压环，文字随之下移。
   - 键盘输入会点亮对应按键：数字、运算符、括号、`Enter`/`=`、`Backspace`→`⌫`、`Esc`→`AC`、`x`→`×`；键入 `sin`/`cos`/`tan`/`sqrt`/`cbrt`/`pi`/`ans` 时对应功能键高亮；函数名后的 `(` 归到该函数键高亮，不会误闪 `(` 键。
   - 点击或按键后保留约 0.17 秒的按下“余辉”（pulse），快速点按也清晰可见；输入逻辑同步处理，动画仅做视觉效果，**不阻塞连续输入**，连打时脉冲自动重置。
   - 错误后直接键入数字或函数名会开始新表达式（例如 `tan(90)` 报错后直接键入 `sin(30)` 可正常计算）。

---

## 3. 功能清单

- **基本运算**：加、减、乘、除、括号、负数（一元负号与 `±` 切换）、小数、清空 `AC`、退格 `⌫`、等号 `=`、实时预览。
- **科学函数**：`sin` `cos` `tan`（DEG / RAD 可切换）、阶乘 `x!`、平方根 `√x`、立方根 `∛x`、平方 `x²`、立方 `x³`、任意次幂 `xʸ`、倒数 `1/x`、常数 `π`、上次结果 `Ans`。
- **隐式乘法**：`2π`、`3(4+5)`、`2sin(30)`、`2√(9)` 等均可直接识别。
- **高精度策略**：
  - 四则运算、整数幂、有理数的完全平方根/立方根/完全方根、阶乘在 **30,000 位十进制数字**以内保持**精确有理数**（`cpp_int` 分子/分母，约分后存储）。
  - 超过精确上限时自动切换到 150 位十进制浮点（`cpp_dec_float<150>`），显示 **100 位有效数字**的科学计数结果，并在状态栏标明 `≈ 近似值`。
  - 无限循环小数（如 `1/3`）显示 100 位有效数字，状态栏同时给出精确分数。
  - 数值超出 `≈ ±10^67,108,864` 的可表示指数范围时给出带估算指数的友好提示（例如 `9^9^9` 提示约为 `10^369,693,099` 并超出上限）。
- **数字分组**：默认不分段；可切换三位一段、四位一段。整数从右向左分组，小数从十分位向右分组；科学计数法的尾数与指数、表达式行不受影响。
- **计算历史**：右侧面板最多保存 80 条记录（`%APPDATA%\PrecisionCalc\history.tsv`），滚轮或拖动滚动条浏览；单击记录可复用结果继续运算；切换分组时历史结果同步重排。
- **便捷操作**：显示区“复制”按钮（或 `Ctrl+C`）复制完整结果；`Ctrl+V` 粘贴并自动过滤表达式；`DEG/RAD` 指示器也可点击切换。

---

## 4. 键盘与按钮

| 按键 | 作用 |
| --- | --- |
| `0-9` `.` `+` `-` `*` `/` `^` `(` `)` `!` | 数字与运算符（同步点亮对应按键） |
| `x` / `X` | 乘号 `×`（点亮 `×` 键） |
| `Enter` 或 `=` | 计算并提交历史（点亮 `=` 键） |
| `Backspace` | 删除最后一个数字/运算符或整个函数名（点亮 `⌫` 键） |
| `Esc` | 清空表达式（点亮 `AC` 键）；在设置页为返回主界面 |
| 字母（原样输入） | 直接键入函数名/常数：`sin(30)`、`cos(60)`、`tan(45)`、`sqrt(16)`、`cbrt(27)`、`pi`、`ans`；输入完整函数名时对应按键高亮 |
| `e`（数字字面量中） | 科学计数法：`1.5e-10`、`2e+30` |
| `Ctrl+C` / `Ctrl+V` | 复制当前结果 / 粘贴表达式（仅主界面） |
| 开始界面 `Enter` / `Space` | 进入主界面 |

### 按钮排布（5 列 × 7 行）

| 第 1 列 | 第 2 列 | 第 3 列 | 第 4 列 | 第 5 列 |
| --- | --- | --- | --- | --- |
| `DEG/RAD` | `sin` | `cos` | `tan` | `AC` |
| `x!` | `x²` | `x³` | `xʸ` | `⌫` |
| `√x` | `∛x` | `(` | `)` | `1/x` |
| `7` | `8` | `9` | `÷` | `π` |
| `4` | `5` | `6` | `×` | `Ans` |
| `1` | `2` | `3` | `−` | `=`（跨两行） |
| `±` | `0` | `.` | `+` | `=`（续） |

- 显示区右上角三个小按钮：`DEG/RAD` 状态、`复制`、`设置`。
- 计算结果产生后，再按 `x²`、`x³`、`x!`、`sin` 等一元操作会立即对 `Ans` 计算并写入历史（例如 `Ans²`）。
- `AC` / `Esc` 只清空当前表达式和显示，不影响 `Ans` 与历史记录；“清空”按钮才会清空历史。

---

## 5. 精度与边界说明

| 项目 | 取值 / 行为 |
| --- | --- |
| 精确有理数 | `cpp_int` 分子/分母，约分；精确上限约 30,000 位十进制数字 |
| 高精度浮点 | `cpp_dec_float<150>`，展示 100 位有效数字；超出精确上限时自动降级 |
| 指数范围 | 约 `±6.7×10^7`（`cpp_dec_float` 上限），越界给出带估算值的错误提示 |
| 精确开方 | 完全平方/立方/小分母有理数方根直接给出精确有理数（如 `√(4/9)` 的状态栏给出精确分数 `2/3`，主显示为 100 位小数） |
| 非完全方根 | 高精度浮点近似（如 `√2`、`∛2`） |
| 阶乘 | 非负整数；在精确位数预算内逐个相乘，超出后用高精度 `lgamma` 计算尾数/指数并在状态栏标记近似 |
| 三角函数 | 默认角度制，`DEG/RAD` 切换；`0`、`±1`、`±1/2` 等特殊值吸附为精确值；`tan(90°)` 等 `cos=0` 处报“无定义” |
| 负数非整数次幂 | 分母为偶数时提示“无定义（结果为复数）”；分母为奇数时给出实数结果（如 `(-8)^(1/3) = -2`） |
| 输入/历史上限 | 表达式最长 5,000 字符；历史最多 80 条；长结果按 4 行（≤150 字符时 3 行大字）分页滚轮浏览 |
| 显示分组 | `不分段`（默认）/ `三位一段` / `四位一段`，只作用于展示 |

示例（默认不分段；切换三位/四位后空格按对应位数插入）：

| 输入 | 显示结果（摘要） | 状态栏 |
| --- | --- | --- |
| `0.1+0.2` | `0.3` | 精确小数 |
| `1/3` | `0.333333…3…`（100 位） | 近似值 · 精确分数 1/3 |
| `100!` | 158 位精确整数 | 精确整数 · 158 位 |
| `2^90000` | 27,093 位精确整数 | 精确整数 · 27093 位 |
| `2^100000` | `9.99002093… × 10³⁰¹⁰²` | 近似值 · 科学计数 · 100 位精度 |
| `8000!` | 27,753 位精确整数（4 行 + 滚动） | 精确整数 · 27753 位 · 滚轮查看 |
| `1000000!` | `8.26393168… × 10⁵⁵⁶⁵⁷⁰⁸` | 近似值 · 科学计数 · 100 位精度 |
| `9^9^9` | 无法计算（提示约为 `10^369,693,099`，超出上限） | 错误详情 |
| `tan(90)` | 无法计算 | `tan 在该角度无定义（cos = 0）` |

---

## 6. 设置与本地数据

| 文件 | 内容 |
| --- | --- |
| `%APPDATA%\PrecisionCalc\settings.tsv` | `first_run_done=1`、`theme=dark\|light`、`grouping=none\|three\|four`；每次修改立即写入 |
| `%APPDATA%\PrecisionCalc\history.tsv` | 最近 80 条计算历史（UTF-8 文本） |

- 首次打开（配置文件不存在）时：显示开始界面、默认暗色主题、默认数字不分段，并立即保存 `first_run_done=1`。
- 删除 `settings.tsv` 会恢复“首次启动”状态（再次显示开始界面并恢复默认设置）；删除 `history.tsv` 只清空历史。
- 所有数据仅保存在本机，不上传任何信息；粘贴内容会被过滤为合法表达式字符。

---

## 7. 项目结构

```text
PrecisionCalc/
├─ PrecisionCalc.exe          # 已构建的 Release 可执行文件（v1.1.0，双击运行）
├─ build.bat                  # 一键构建 Release；build.bat debug 构建调试版
├─ run.bat                    # 构建 Release 并启动
├─ install-start-menu.bat     # 添加开始菜单快捷方式（当前用户 / -AllUsers）
├─ uninstall-start-menu.bat   # 移除开始菜单快捷方式
├─ CMakeLists.txt             # CMake 工程（应用 + 引擎回归测试）
├─ src/
│  ├─ main.cpp                # wWinMain、GDI+ 启动/关闭
│  ├─ app.h                   # ui::run 接口
│  ├─ app_internal.h          # UI 共用布局常量、控件/历史/主题状态、App 类声明
│  ├─ app.cpp                 # 窗口、DPI、设置持久化、页面切换、输入逻辑、历史、剪贴板、事件分发
│  ├─ app_paint.cpp           # GDI+ 绘制：主界面、开始页、设置页、双主题取色、按键/控件按压渲染
│  ├─ theme.h / theme.cpp     # 暗色 / 亮色完整语义配色表
│  └─ engine.cpp / engine.h   # 词法/语法分析、精确有理数、高精度浮点、格式化与数字分组
├─ assets/
│  ├─ app.ico                 # 多尺寸图标（由 tools/make_icon.py 生成）
│  ├─ app.manifest            # PerMonitorV2 DPI 感知、长路径、Win10/11 兼容性
│  └─ app.rc                  # 图标、manifest、版本信息资源（1.1.0.0）
├─ tests/test_engine.cpp      # 引擎回归测试（CTest 可执行）
├─ tools/make_icon.py         # 纯 Python 重新生成图标（无第三方依赖）
├─ tools/start-menu.ps1       # 开始菜单快捷方式创建/移除（供 .bat 调用）
├─ docs/screenshots/          # 界面截图
├─ .vscode/                   # VS Code 构建/调试/IntelliSense 配置
└─ build/、build-debug/       # 构建产物（可删除，重新生成）
```

### 模块说明

- **`engine`**：`Value` 为不可变值对象，要么是精确有理数，要么是 150 位十进制浮点；`EvalResult.display` 按当前 `DigitGrouping` 格式化，`plain` 永远不带分组空格，便于复制/复用/历史存储。分组只影响 `groupIntegerDigits` / `groupFractionDigits`。
- **`app.cpp`**：负责窗口与 Per-Monitor V2 DPI 适配、`settings.tsv`/`history.tsv` 读写、三页面切换（Welcome / Calculator / Settings）、页面控件 `UiControl`、按键逻辑、剪贴板、鼠标/键盘事件、按下脉冲计时器 `onAnimTimer`。
- **`app_paint.cpp` + `theme`**：所有颜色来自 `Theme` 语义表；`drawButtons`/`drawActionButton` 统一根据 `pressed` 与 `pulse` 渲染按下反馈；`paint()` 用显式 `UnitPixel` 将后缓冲逐像素拷到窗口。
- **原有计算逻辑**：`src/engine.*` 的运算与 `cpp_int` 高精度实现保持不变，仅新增显示分组参数；`app.cpp` 的输入语义（AC、退格、`±`、错误恢复等）保持原行为。

---

## 8. 在 VS Code 中构建与运行

本机环境：Windows + **VS Code**、`D:\mingw64\bin`（MinGW-w64 GCC 16.1.0，UCRT）、Boost 位于 `E:\boost_1_93_0`。项目已提供 `.vscode` 配置。

1. 用 VS Code 打开项目文件夹 `E:\PrecisionCalc`（“文件 → 打开文件夹”）。
2. 按 **`Ctrl+Shift+B`** 执行默认构建任务 **“PrecisionCalc: 构建 (Release)”**；或在终端运行：
   ```bat
   build.bat
   ```
   构建成功后会在项目根目录生成/更新 `PrecisionCalc.exe`，并自动运行引擎测试。
3. 按 **`F5`** 以 gdb 调试 Debug 版（先执行“PrecisionCalc: 构建 (Debug)”，产物在 `build-debug\bin\PrecisionCalc.exe`）。
4. 任务“PrecisionCalc: 构建并运行”（或双击 `run.bat`）会构建后直接启动。

可选：安装微软官方 **C/C++** 扩展获得 IntelliSense 与 `cppdbg` 调试支持；不需要 CMake Tools 扩展。路径不同时修改 `.vscode/launch.json`、`.vscode/c_cpp_properties.json` 或设置 `BOOST_ROOT`。

### 命令行构建（可选）

```bat
:: Release（默认查找 D:\mingw64\bin 的 g++ 与 E:\boost_1_93_0）
build.bat

:: Boost 在其他位置时：
set BOOST_ROOT=C:\path\to\boost_1_xx_0
build.bat

:: Debug 版（带符号，供 gdb 使用）
build.bat debug
```

等价的手工 CMake 流程：

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_CXX_COMPILER=g++ -DCMAKE_RC_COMPILER=windres ^
      -DBOOST_ROOT=E:/boost_1_93_0
cmake --build build
ctest --test-dir build --output-on-failure
copy build\bin\PrecisionCalc.exe .
```

没有 Ninja 时把 `-G Ninja` 换成 `-G "MinGW Makefiles"`。

### 构建要点

- `-mwindows -municode` 生成 GUI 程序并使用 `wWinMain` 入口，双击不会出现控制台窗口。
- `-static -static-libgcc -static-libstdc++` 静态链接运行库，生成的 exe 不依赖 MinGW 运行库 DLL。
- `assets/app.rc` 嵌入图标、清单与版本信息；Boost 仅头文件使用，无需单独编译 Boost。
- **WinLibs/binutils 兼容处理**：部分较新的 MinGW 工具链自带 `default-manifest.o`，嵌入自定义清单时会报 `.rsrc merge failure: multiple non-default manifests`。`CMakeLists.txt` 会在 `build/gcc-stub/` 生成一个空的 `default-manifest.o` 并通过 `-B` 让链接器优先找到它，无需修改工具链目录。
- 若提示找不到 Boost，请设置 `BOOST_ROOT` 指向包含 `boost\multiprecision\cpp_int.hpp` 的根目录；若缺少 `g++`/`cmake`/`ninja`，请确认 `D:\mingw64\bin` 在 `PATH` 中或修改 `build.bat`。
- 不推荐手写 g++ 命令：手动编译需要自行处理 `.rc` 资源编译、入口参数与 manifest 兼容问题，直接使用 CMake / `build.bat` 即可。

### 测试

```bat
ctest --test-dir build --output-on-failure
```

测试覆盖：四则运算与优先级、负数/小数/括号/隐式乘法、自动补右括号、精确小数与循环小数、精确/近似幂与方根、阶乘（`0!`、`100!`、`1000!`、`5000!`、`50000!` 级近似）、特殊角与无定义点、角度/弧度切换、`2^90000` 精确大整数、`10^1000000` 科学计数、`9^9^9` 溢出估算、字面量溢出，以及**默认不分段 / 三位一段 / 四位一段**在整数、小数、循环小数、科学计数和状态栏上的表现。

---

## 9. 已知限制

- 仅支持实数运算，不提供复数、反三角函数、对数/指数函数、百分比、程序员进制等模式。
- 精确结果超过 30,000 位后降级为 100 位有效数字的科学计数近似值；整数阶乘参数极大或指数极大时给出溢出估算提示。
- 精确整数/分数受运行电脑可用内存与 30,000 位精确位上限共同约束；超大结果会占用较多内存并改用科学计数近似。
- 开始界面只在首次启动（无 `settings.tsv` 或 `first_run_done=0`）自动显示，或由“设置 → 重新显示开始界面”手动打开；不会在每次启动时重复弹出。
- 窗口为固定逻辑比例（1000×650）并按显示器 DPI 自动缩放，不支持手动拖拽改变大小；在 150% 等原生比例下窗口底部装饰边距可能轻微位于任务栏下方，但所有控件均完整可见。
- 设置与历史按 Windows 用户账户保存在 `%APPDATA%\PrecisionCalc` 下，不随 exe 漫游。

## 10. 许可

MIT License，详见 `LICENSE`。
