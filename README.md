# Qt5 工业级白板工具 v2.0

> 基于 QGraphicsView 框架，采用 **插件化 + 工程化**设计原则，  
> 集成 **6 大工业级拓展功能模块**的完整 C++ 白板开发方案

<img width="1920" height="1080" alt="课件" src="https://github.com/user-attachments/assets/e8d69dd3-3c5c-453e-910c-65e6584fc2d8" />

---

## 🚀 项目概述

本项目在 Qt5 白板基础版本之上，完成了 6 大工业级扩展功能的完整实现。  
开发环境：**Qt5.x + VS2017 + C++14 + Windows 平台**

---

## 📐 核心架构

```
WhiteboardScene (QGraphicsScene)
├── LayerManager          ← 图层管理器
│   ├── BackgroundLayer   ← 背景层  [Z=0]
│   ├── DrawingLayer      ← 绘图层  [Z=10]
│   ├── TextLayer         ← 文字层  [Z=20]
│   └── ToolLayer         ← 工具层  [Z=30]
├── QUndoStack            ← 撤销/重做栈（容量100步）
├── DrawingTool（抽象基类）
│   ├── RulerTool         ← 直尺
│   ├── ProtractorTool    ← 量角器
│   ├── CompassTool       ← 圆规
│   ├── TextTool          ← 文字输入
│   └── BrushTool         ← 毛笔效果
└── Modules（插件化模块）
    ├── EraserTool        ← 橡皮擦（点/区域）
    ├── ExportManager     ← 导出管理器
    ├── WebPageWidget     ← 网页+标注
    ├── ShapeLibrary      ← 形状库
    └── CalligraphyTemplate ← 书法字帖
```

---

## 🎯 六大功能模块详解

### 模块1：撤销 / 重做 / 橡皮擦
- **文件**：`src/modules/undo/UndoCommands.{h,cpp}`, `EraserTool.{h,cpp}`
- **特性**：
  - 基于 `QUndoStack` 实现统一的操作管理，容量 100 步
  - 支持 AddStroke / RemoveItems / AddText / MoveItem / AddShape 5 种命令
  - 橡皮擦支持 **点擦除**（随鼠标轨迹实时擦除）和 **区域擦除**（矩形框选）
  - 所有擦除操作均可撤销/重做
  - 快捷键：`Ctrl+Z` 撤销，`Ctrl+Y` 重做

### 模块2：图层管理
- **文件**：`src/modules/layers/LayerManager.{h,cpp}`, `LayerItem.{h,cpp}`
- **四层架构**（Z值从低到高）：

  | 图层 | Z值 | 用途 |
  |------|-----|------|
  | 背景层 | 0  | 白色背景、网格 |
  | 绘图层 | 10 | 笔迹、形状 |
  | 文字层 | 20 | 文字图元 |
  | 工具层 | 30 | 直尺/量角器叠加显示 |

- 每层支持：**显示/隐藏、锁定（禁止编辑）、透明度（0-100%）**
- 图层面板实时操作，变更立即生效

### 模块3：导出功能
- **文件**：`src/modules/export/ExportManager.{h,cpp}`
- **支持格式**：

  | 格式 | 类型 | 特点 |
  |------|------|------|
  | PNG  | 位图 | 支持透明背景、自定义DPI |
  | JPG  | 位图 | 可调质量（0-100） |
  | SVG  | 矢量 | 无损缩放，适合打印 |
  | PDF  | 文档 | 支持元数据（标题/作者） |

- 快捷键：`Ctrl+E` 打开导出对话框

### 模块4：打开网页 + 标注
- **文件**：`src/modules/webpage/WebPageWidget.{h,cpp}`
- **特性**：
  - 基于 `QWebEngineView` 内嵌完整 Chromium 浏览器
  - 标注覆盖层（`WebAnnotationOverlay`）透明浮层捕捉鼠标
  - 标注模式：**画笔、荧光笔（透明效果）、箭头**
  - 标注可撤销（Undo），可一键清除
  - 支持截图导出（合并网页+标注图层）
  - 标注时网页交互停用，关闭标注模式后恢复正常浏览

### 模块5：形状库
- **文件**：`src/modules/shapes/ShapeLibrary.{h,cpp}`, `ShapeItem.{h,cpp}`
- **15 种内置形状**：

  | 分类 | 形状 |
  |------|------|
  | 基础 | 直线、矩形、圆角矩形、椭圆、三角形、直角三角形、菱形、五边形、六边形、五角星 |
  | 箭头 | 单向箭头、双向箭头 |
  | 标注 | 云朵（贝塞尔）、心形（贝塞尔）、十字 |

- **与直尺/圆规/量角器联动**：
  - 直尺绘制时吸附至 15° 角度网格
  - 形状端点/中心点自动吸附（半径 15px）
  - 网格吸附（30px 间距）

### 模块6：书法字帖模板
- **文件**：`src/modules/calligraphy/CalligraphyTemplate.{h,cpp}`, `StrokeScorer.{h,cpp}`
- **特性**：
  - 支持 **楷书、行书、隶书** 三种字体风格
  - 内置 40+ 常用汉字字帖数据
  - **米字格/九宫格辅助线**，帮助定位笔画
  - 字帖底图以半透明方式叠加显示（透明度可调）
  - **笔画提示**：逐笔高亮显示当前应写的笔画，彩色区分
  - **评分系统**（StrokeScorer）：
    - 方向直方图相似度（笔画形状分析）
    - 豪斯多夫距离（路径匹配）
    - 路径等距重采样（64点）确保公平比较
    - 综合得分 = 笔形45% + 位置25% + 笔顺20% + 结构10%
    - 分级反馈：优/良/中/差/需重练

---

## 🛠 绘图工具

### 毛笔工具（手写字转毛笔字）
- **速度感应笔宽**：速度慢→宽（按压感），速度快→细（提笔感）
- **指数移动平均**平滑速度，避免抖动
- **变宽路径渲染**：左右边缘多边形合并，真实毛笔形态
- **墨色湿润效果**：笔画行进中自然淡出

### 直尺工具
- 角度吸附（15°倍数），实时显示长度+角度标注
- 拖动预览线，释放提交到撤销栈

### 量角器工具
- 半圆形量角器，0-180° 刻度精确标注
- 可拖动位置，可测量两条线的夹角
- 蓝色/红色双线实时角度显示

### 圆规工具
- 点击设圆心，拖拽确定半径
- 实时预览圆形+圆规两脚动画
- 半径数值实时标注

---

## 🏗 编译指南

### 方法一：Qt qmake + VS2017

```cmd
:: 1. 打开 VS2017 x64 Native Tools 命令提示符
:: 2. 确认 Qt5 路径（修改为你的Qt安装目录）
set QTDIR=C:\Qt\5.15.2\msvc2017_64
set PATH=%QTDIR%\bin;%PATH%

:: 3. 生成 VS 工程文件
cd C:\path\to\Whiteboard
qmake -tp vc Whiteboard.pro

:: 4. 用 VS2017 打开生成的 .vcxproj 或 .sln 文件编译
```

### 方法二：CMake + VS2017

```cmd
mkdir build && cd build
cmake .. -G "Visual Studio 15 2017 Win64" ^
  -DQt5_DIR="C:/Qt/5.15.2/msvc2017_64/lib/cmake/Qt5"
cmake --build . --config Release
```

### 方法三：直接在 Qt Creator 中打开

1. 打开 `Whiteboard.pro`
2. 配置 Qt5 + MSVC2017 套件
3. 构建并运行

---

## ⚙ 环境要求

| 依赖 | 版本 | 说明 |
|------|------|------|
| Qt   | 5.9+ | 推荐 5.15.x |
| MSVC | 2017 | 需要 C++14 支持 |
| Windows | 10+ | 需要 OpenGL 3.3+ |
| WebEngine | Qt5 | 需单独安装 QtWebEngine 组件 |

### Qt 模块依赖
```
QT += core gui widgets printsupport svg webenginewidgets
```

---

## 📁 项目结构

```
Whiteboard/
├── Whiteboard.pro          ← qmake 项目文件
├── CMakeLists.txt          ← CMake 项目文件
├── README.md               ← 本文档
├── resources/
│   └── resources.qrc       ← 资源文件
└── src/
    ├── main.cpp            ← 程序入口
    ├── core/               ← 核心框架
    │   ├── WhiteboardScene.{h,cpp}   ← 白板场景
    │   ├── WhiteboardView.{h,cpp}    ← 白板视图（缩放/平移）
    │   ├── WhiteboardApp.{h,cpp}     ← 应用程序封装
    │   └── PluginInterface.h          ← 插件化接口定义
    ├── modules/
    │   ├── undo/           ← 撤销/重做/橡皮擦模块
    │   │   ├── UndoCommands.{h,cpp}
    │   │   └── EraserTool.{h,cpp}
    │   ├── layers/         ← 图层管理模块
    │   │   ├── LayerManager.{h,cpp}
    │   │   └── LayerItem.{h,cpp}
    │   ├── export/         ← 导出模块
    │   │   └── ExportManager.{h,cpp}
    │   ├── webpage/        ← 网页+标注模块
    │   │   └── WebPageWidget.{h,cpp}
    │   ├── shapes/         ← 形状库模块
    │   │   ├── ShapeLibrary.{h,cpp}
    │   │   └── ShapeItem.{h,cpp}
    │   └── calligraphy/    ← 书法字帖模块
    │       ├── CalligraphyTemplate.{h,cpp}
    │       └── StrokeScorer.{h,cpp}
    ├── tools/              ← 绘图工具
    │   ├── DrawingTool.{h,cpp}     ← 工具基类
    │   ├── RulerTool.{h,cpp}       ← 直尺
    │   ├── ProtractorTool.{h,cpp}  ← 量角器
    │   ├── CompassTool.{h,cpp}     ← 圆规
    │   ├── TextTool.{h,cpp}        ← 文字输入
    │   └── BrushTool.{h,cpp}       ← 毛笔效果
    └── ui/                 ← 界面层
        ├── MainWindow.{h,cpp}      ← 主窗口
        ├── ToolBar.{h,cpp}         ← 左侧工具栏
        ├── LayerPanel.{h,cpp}      ← 图层管理面板
        ├── ColorPicker.{h,cpp}     ← 颜色+笔宽选择器
        └── CalligraphyPanel.{h,cpp}← 书法字帖面板
```

---

## ⌨ 快捷键一览

| 快捷键 | 功能 |
|--------|------|
| `Ctrl+Z` | 撤销 |
| `Ctrl+Y` | 重做 |
| `Ctrl+E` | 导出 |
| `Ctrl+W` | 打开网页 |
| `Ctrl++` | 放大 |
| `Ctrl+-` | 缩小 |
| `Ctrl+0` | 重置缩放 |
| `P` | 钢笔工具 |
| `B` | 毛笔工具 |
| `E` | 橡皮擦 |
| `T` | 文字输入 |
| `R` | 直尺 |
| `A` | 量角器 |
| `C` | 圆规 |
| `S` | 形状库 |
| `V` | 选择工具 |
| 中键拖动 | 平移画布 |
| `Alt+` 左键拖 | 平移画布 |
| `Ctrl+` 滚轮 | 缩放画布 |

---

## 🔧 扩展与定制

### 添加自定义形状
```cpp
// 在 ShapeLibrary.cpp 中的 createShapePath 函数添加 case
case Shape_Custom: {
    QPainterPath path;
    // 使用 path.moveTo/lineTo/quadTo/cubicTo 绘制自定义路径
    return path;
}
```

### 添加新的 Undo Command
```cpp
// 继承 QUndoCommand
class MyCustomCommand : public QUndoCommand {
    void undo() override { /* 撤销逻辑 */ }
    void redo() override { /* 执行/重做逻辑 */ }
};
// 使用
scene->undoStack()->push(new MyCustomCommand(...));
```

### 扩展书法字帖数据库
在 `CalligraphyTemplate.cpp` 的 `strokeDB` Map 中添加汉字笔画数据：
```cpp
strokeDB["春"] = {
    {"横（1）", QColor(255,0,0), {{0.15,0.25},{0.85,0.25}}},
    // ... 更多笔画
};
```

---

## 📝 设计原则

- **插件化**：每个功能模块（undo/layers/export/webpage/shapes/calligraphy）独立成模块，可单独集成
- **工程化**：统一 QUndoStack 管理所有操作，图层分层解耦，接口清晰
- **高性能**：QGraphicsView 硬件加速渲染，SmartViewportUpdate 策略
- **可维护**：文件按模块组织，每个类职责单一，命名规范统一

---

*Copyright © 2026 Qt5 Whiteboard Dev Team. All rights reserved.*
