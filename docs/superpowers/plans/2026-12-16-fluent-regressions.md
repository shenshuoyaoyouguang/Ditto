# Fluent UI 回归修复实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 修复 Fluent UI 已确认的 DPI、主题刷新、键盘可达和原生控件主题缺口，并为纯逻辑行为添加回归测试。

**Architecture:** 继续使用 MFC/C++17 和现有 FluentOptionPaint、ThemeTokenSnapshot。按独立源码归属拆成小任务，字体与主题分别负责自己的模块；UI integration 调用这些接口，不引入第三方依赖。

**Tech Stack:** MFC/C++17, Win32 GDI, GDI+, 现有独立 C++ 测试。

**Spec:** `docs/superpowers/specs/2026-12-16-fluent-regressions-design.md`

## Global Constraints

- 剪贴数据、DB schema、网络行为和 Windows UI 技术栈不变。
- 字体以 DPI 为键缓存，字体对象在进程期保持有效。
- Fluent 基类公开主题刷新接口；现有顶层窗口广播调用接口更新画刷并重绘。
- 侧栏成为 Tab 停靠控件，支持方向键、Home/End、Enter/Space，并显示键盘焦点；筛选行为复用现有 parent notification。
- 复用 `FluentOptionPaint` 实现现有复选框/单选框/下拉框绘制能力，避免再造控件层。
- 把 `Text.Primary` 审计阈值设为 7:1；不自动改写用户主题颜色，只让审计正确暴露不符合的主题。
- 删除“paint 时重采样缩略图”的过时计划，现实现已由后台线程预缩放并缓存。
- Windows/MFC 行为由 Windows CI 编译及人工 GUI 检查；纯逻辑回归测试使用现有独立 C++ 测试模式。
- MSBuild 不会自动发现 `src/` 文件；新增顶层源/头文件要登记 `.vcxproj` 与 `.filters`。

## Review Focus

- 混合 DPI 窗口不得因另一窗口重新布局而失去有效 HFONT；由 Task 1 的纯数据 DPI 缓存策略测试覆盖。
- 主题切换时多个已打开的 Fluent 窗口都要重建画刷；MFC 广播由 Task 2 自查调用路径，Windows GUI 验收。
- 侧栏方向键边界和 Space/Enter 当前项选择不能错位；由 Task 3 的纯逻辑按键映射测试覆盖。
- 拥有 DDX_Control 的按钮和组合框必须保留现有绑定与消息处理；Task 4 通过 Windows 构建及人工操作验收。
- 旧主题中低对比度的 Text.Primary 保持原色但需被审计报告；Task 5 测试 7:1 与普通文本 4.5:1 的分界。

---

### Task 1: DPI 隔离的字体缓存

**Files:**
- Modify: `src/Fonts.h`
- Modify: `src/Fonts.cpp`
- Create: `src/FontCachePolicy.h`
- Test: `tests/test_font_cache_policy.cpp`
- Modify: `.github/workflows/pull_request.yml`

**Interfaces:**
- Produces: `ditto::fonts::FindFontSet(const std::vector<FontKey>& keys, UINT dpi, const std::wstring& family)` 返回匹配 DPI/字体家族的槽位索引，不存在时返回 -1。字体句柄按 DPI 与家族永久缓存，切换后仍保留旧句柄。

- [ ] **Step 1: 写测试**：96 DPI/Segoe UI 和 144 DPI/Segoe UI 分别不相同；再次查询前者命中原槽位；相同 DPI 的不同字体家族不共用槽位。
- [ ] **Step 2: 验证 RED**：按测试文件注释的 `cl /nologo /std:c++17 /W4 /EHsc /I src` 命令运行，因策略接口缺失/不支持而失败。
- [ ] **Step 3: 实现最小字体槽位策略**；`AppFonts::Get/Init` 使用 `(dpi,family)` 字体组，保留旧句柄至进程结束，不再因某窗口 DPI/主题字体变化删除其他窗口正在使用的 HFONT。
- [ ] **Step 4: 验证 GREEN**：同一测试命令通过；项目 CI 可运行测试一并通过。

### Task 2: 打开 Fluent 窗口主题刷新

**Files:**
- Create: `src/ThemeRefreshPolicy.h`
- Test: `tests/test_theme_refresh_policy.cpp`
- Modify: `src/FluentDialog.h`
- Modify: `src/FluentDialog.cpp`
- Modify: `src/MainFrm.cpp`
- Modify: `src/OptionsSheet.cpp`
- Modify: `.github/workflows/pull_request.yml`

**Interfaces:**
- Produces: `CFluentDialog::RefreshThemeColors()` 与 `CFluentPropertyPage::RefreshThemeColors()`：从当前 token 快照重建画刷并重绘窗口及子控件。

- [ ] **Step 1: 写测试**：`ThemeRefreshPolicy::NeedsBrushRefresh` 对首次创建与任一 Surface.Base/Surface.Elevated 变化返回 true，对相同颜色返回 false。
- [ ] **Step 2: 验证 RED**：独立测试因策略接口缺失而失败。
- [ ] **Step 3: 实现基类刷新入口**，并在 `RefreshCaptionColorsProc` 中对 Fluent dialogs/pages 执行刷新；Options 自身刷新其导航背景并将活动页纳入广播。
- [ ] **Step 4: 验证 GREEN**：策略测试通过；Windows CI 编译验证消息映射、MFC 类型分派。

### Task 3: 侧栏键盘导航

**Files:**
- Create: `src/SidebarKeyboard.h`
- Modify: `src/Sidebar.h`
- Modify: `src/Sidebar.cpp`
- Test: `tests/test_sidebar_keyboard.cpp`

**Interfaces:**
- Produces: `ditto::ui::MoveSidebarSelection(int current, int key, int count)`；方向键循环移动，Home/End 跳首尾，Space/Enter 保持当前选择并触发通知。

- [ ] **Step 1: 写测试**：方向键环绕、Home/End、Space/Enter 以及非法当前索引边界。
- [ ] **Step 2: 验证 RED**：独立测试编译运行，因映射函数缺失失败。
- [ ] **Step 3: 实现映射并接入 `CSidebar`**：增加 `WS_TABSTOP`、焦点状态与 ring、键盘消息；通过现有 `NM_SIDEBAR_VIEW_CLICKED` 复用筛选路径。
- [ ] **Step 4: 验证 GREEN**：单元测试通过；Windows GUI 走查 Tab → 侧栏、方向键、Home/End、Enter/Space。

### Task 4: 安装现有 Fluent 原生控件绘制

**Files:**
- Create: `src/FluentOptionSubclass.h`
- Create: `src/FluentOptionSubclass.cpp`
- Create: `src/FluentOptionKind.h`
- Test: `tests/test_fluent_option_kind.cpp`
- Modify: `src/FluentOptionPaint.cpp`
- Modify: `src/FluentOptionPaint.h`
- Modify: `src/FluentDialog.cpp`
- Modify: `src/FluentDialog.h`
- Modify: `src/CP_Main.vcxproj`
- Modify: `src/CP_Main.vcxproj.filters`
- Modify: `.github/workflows/pull_request.yml`

**Interfaces:**
- Produces: `FluentOptionSubclass::Install(HWND parent)`，安裝子控件 subclass，按 `FluentOptionKind::Classify(const wchar_t* className, DWORD style)` 将 checkbox/radio/combo/button 的 WM_PAINT/WINDOW messages 导向现有 FluentOptionPaint，同时保留默认按钮命令语义和 DDX 所有权。分类策略是 MFC-free seam。

- [ ] **Step 1: 写测试**：`test_fluent_option_kind` 覆盖 push button / checkbox / auto checkbox / radio / combo / unsupported class 与 style。
- [ ] **Step 2: 验证 RED**：独立测试因分类接口缺失而失败。
- [ ] **Step 3: 实现 subclass 安装与移除**，生命周期绑定父 dialog/page；不截断鼠标/键盘状态和 combo 展开行为；仅对支持的样式接管绘制。
- [ ] **Step 4: 验证 GREEN**：独立分类测试、源码一致性脚本、Windows Release 构建；人工检查不同控件与标准按钮行为。

### Task 5: 对比度审计 7:1

**Files:**
- Modify: `src/ThemeTokens.h`
- Modify: `src/ThemeColorMath.h`
- Modify: `src/Theme.cpp`
- Test: `tests/test_theme_tokens.cpp`

**Interfaces:**
- 保持现有颜色不被自动改写；`AuditContrast` 报告 `Text.Primary / Surface.Base` 低于 7:1。

- [ ] **Step 1: 写测试**：在 theme token 测试中使用独立已知色对，证明 4.5:1 至 7:1 之间的主文本不满足门槛，默认 Fluent Light/Dark 的主文本满足 7:1。
- [ ] **Step 2: 验证 RED**：运行现有 `test_theme_tokens`，新断言失败。
- [ ] **Step 3: 实现阈值一致化**：审计门槛 7:1，派生主文本/legacy 主题策略若当前没有纠正机制则只报告，不擅自重着色；注释准确区分审计和派生。
- [ ] **Step 4: 验证 GREEN**：theme token/colors 测试通过，并运行全部独立测试。

### Task 6: 设计文档过期事项修订

**Files:**
- Modify: `docs/design/ui-fluent-redesign-plan.md`
- Modify: `docs/superpowers/specs/2026-12-16-fluent-regressions-design.md`
- Modify: `.github/workflows/pull_request.yml`

- [ ] 将所有新建的纯 C++ 回归测试按 CI 现有格式加入 `.github/workflows/pull_request.yml`。
- [ ] 删除 paint 时重采样/LRU 缓存建议，替换为当前后台预缩放缓存的事实；新增实现记录指向本计划交付的修复和未执行的 Windows GUI 验收。
- [ ] 核对 §4.5、§5.3、§8 和附录引用无相互矛盾。

## 收尾验证

- 运行 `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-vcxproj-consistency.ps1`（Windows 环境）。
- 运行 `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-resource-ids.ps1`（Windows 环境）。
- 按 `.github/workflows/pull_request.yml` 运行所有独立 `tests/test_*.cpp`；`test_xml_parity` 在 vcpkg tinyxml2 环境执行。
- 运行 `msbuild CP_Main_10.sln /p:Configuration=Release /p:Platform=x64`。
- Windows GUI 矩阵：混合 100%/150% DPI、亮暗切换时多个打开窗口、侧栏纯键盘操作、对话框原生控件亮暗模式。
