# 编译修复说明 - BugFix Report

## 修复时间
2026-03-25

## 修复概览

共修复 **12 处** 编译错误/警告/运行时 bug，分布在 8 个文件中。

---

## 详细修复列表

### 1. `WhiteboardApp.h` — 高DPI属性调用位置错误
**问题**：`QApplication::setAttribute(AA_EnableHighDpiScaling)` 必须在 `QApplication` 对象构造**之前**调用。放在构造函数内无效，且 `AA_UseDesktopOpenGL` 在构造后调用无意义。

**修复**：移除构造函数内的 `setAttribute` 调用，保留 `main.cpp` 中正确的调用位置。

---

### 2. `WhiteboardView.cpp` — 缺少 `<QtMath>` 头文件
**问题**：`qFloor()` 函数来自 `<QtMath>`，缺少包含导致编译错误。

**修复**：添加 `#include <QtMath>`。

---

### 3. `ExportManager.cpp` — `printer.pageRect()` 返回类型不匹配
**问题**：`QPrinter::pageRect()` 无参版本在 Qt5 中返回 `QRect`（整型矩形），但代码将其用于 `QRectF`。

**修复**：改用 `printer.pageRect(QPrinter::DevicePixel)` 明确返回 `QRectF`。

---

### 4. `StrokeScorer.cpp` — 未使用变量
**问题**：声明了 `QRectF inter` 和 `qreal coverageRatio` 但从未使用，MSVC `/W3` 下产生警告（C4189）。

**修复**：删除两个未使用变量。

---

### 5. `CalligraphyTemplate.cpp` — `QFontDatabase` 临时对象
**问题**：`QFontDatabase()` 每次调用都构造临时对象，在某些 Qt5 版本中 `QFontDatabase` 默认构造函数已标记为 `deprecated`（Qt5.13+）。

**修复**：声明单个 `QFontDatabase fdb` 实例复用。

---

### 6. `LayerPanel.cpp` — 内存管理 bug（悬空指针）
**问题**：代码先创建 `hbox`（传入 container 作为父指针）作为 container 的布局，然后又 `delete container->layout()` 删除该布局，最后调用 `container->setLayout(vbox)`。`delete container->layout()` 实际上删除了 `hbox` 本身，而 `vbox->addLayout(hbox)` 此时访问已删除的指针，导致未定义行为/崩溃。

**修复**：将 `vbox` 作为 container 的直接布局，`hbox` 作为 `vbox` 的子布局，不再需要 `delete` 操作。

---

### 7. `RulerTool.cpp` / `CompassTool.cpp` / `BrushTool.cpp` — 双重 addItem 注释完善
**问题**：`addItem()` 后立即 `undoStack()->push(cmd)` 时，`push` 会调用命令的 `redo()`。由于 `m_ownsItem` 初始为 `false`，`redo()` 不会重复 `addItem`，逻辑正确。但注释缺失导致代码意图不明确。

**修复**：添加清晰注释说明不会重复添加的原因。

---

### 8. `WhiteboardScene.h/.cpp` — 工具分发逻辑缺失
**问题**：`WhiteboardScene` 的鼠标事件没有将 Ruler/Protractor/Compass/Text/Eraser 工具事件分发给对应工具类，所有工具切换后无法生效。

**修复**：
- `WhiteboardScene.h` 新增 `setActiveTool(DrawingTool*)` 和 `setEraserTool(EraserTool*)` 接口
- `WhiteboardScene.cpp` 在 `mousePressEvent/mouseMoveEvent/mouseReleaseEvent` 中加入工具分发逻辑
- `MainWindow.cpp` 中工具切换槽函数同步注入工具到场景

---

### 9. `MainWindow.cpp` — 缺少 `<QFileInfo>` 头文件
**问题**：`updateTitle()` 中使用了 `QFileInfo` 但未包含头文件。

**修复**：添加 `#include <QFileInfo>`。

---

### 10. `MainWindow.cpp` — stylesheet 引用不存在的图标资源
**问题**：`QDockWidget` 样式表中 `titlebar-close-icon: url(:/icons/close.png)` 引用了不存在的资源文件，会产生运行时警告。

**修复**：移除该样式属性。

---

### 11. `ProtractorTool.cpp` — 未使用的函数参数
**问题**：`onMouseRelease(pos, btn)` 中两个参数均未使用，MSVC `/W3` 下产生 C4100 警告。

**修复**：将参数改为 `/*pos*/` `/*btn*/` 注释形式。

---

### 12. `TextTool.cpp` — 未使用的 include 和变量
**问题**：`#include <QInputDialog>`、`#include <QFontDialog>` 未使用；`bool ok = false` 变量未使用。

**修复**：删除未使用的 include 和变量。

---

### 13. `Whiteboard.pro` — 添加 `/utf-8` 编译选项
**问题**：MSVC 2017 默认不以 UTF-8 解析源文件，中文字符串和注释可能导致编译警告甚至乱码。

**修复**：添加 `QMAKE_CXXFLAGS += /utf-8` 和 `wd4458`（局部变量遮蔽）警告禁用。

---

## 编译方法

### 方法一：qmake + VS2017（推荐）
```batch
build_msvc.bat
```

### 方法二：CMake + VS2017
```batch
build_cmake.bat
```

### 手动步骤
```cmd
# 设置环境
set QTDIR=C:\Qt\5.15.2\msvc2017_64
set PATH=%QTDIR%\bin;%PATH%

# 初始化 MSVC 环境
"C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\VC\Auxiliary\Build\vcvars64.bat"

# 生成工程并编译
cd Whiteboard
qmake Whiteboard.pro -spec win32-msvc
nmake release
```

---

## 依赖要求

| 组件 | 版本要求 |
|------|---------|
| Qt | 5.9+ (推荐 5.15.2) |
| MSVC | VS2017 (v141) |
| 平台工具集 | x64 |
| Qt 模块 | Core, Gui, Widgets, PrintSupport, Svg, WebEngineWidgets |

> **注意**：`QWebEngineWidgets` 需要 x64 平台，不支持 x86 编译。
