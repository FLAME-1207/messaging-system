# Qt-1 工程骨架学习说明

> 适用代码：`master@0bdc71b` 的 `client/qt/`。本文面向没有 Qt 基础、但已经学习过 C++ 类、构造函数、指针、RAII 和 CMake 的读者。目标不是一次学完 Qt，而是读懂 Qt-1 的 392 行手写生产代码。

## 1. 学完本节应该能说明什么

读完本文后，你应当能够说明：

1. `QApplication` 为什么必须在窗口之前创建，以及 `exec()` 为什么通常写在 `main()` 最后；
2. Qt 父子对象树如何释放窗口里的控件，为什么这里没有逐个 `delete QLabel`；
3. `QMainWindow`、`QWidget`、布局和 `QStackedWidget` 分别负责什么；
4. `Q_OBJECT`、AUTOMOC、QRC 和 AUTORCC 为什么会参与编译；
5. 地址配置怎样从命令行流入窗口，为什么 `AppConfig` 不需要继承 `QObject`；
6. 三组 Qt Test 分别保护哪些成功、失败和边界行为。

本阶段还没有真正使用 HTTP、WebSocket、信号槽或业务页面。看到这些名词时先知道它们属于后续阶段，不需要现在提前掌握。

## 2. 先把 Qt 映射回熟悉的 C++

Qt 不是另一门语言。当前项目依旧使用 C++17，只是引入了一套 GUI、事件系统、容器和构建工具。

| 普通 C++ 概念 | Qt-1 中的对应物 | 当前用途 |
|---|---|---|
| `main()` | `main.cpp` | 创建应用对象和主窗口 |
| 栈对象与 RAII | `QApplication application`、`AppWindow window` | 离开 `main()` 时自动析构 |
| 类继承 | `AppWindow : public QMainWindow` | 在 Qt 主窗口能力上增加项目页面 |
| 构造函数注入 | `AppWindow(const AppConfig& config)` | 把已校验地址交给窗口展示 |
| 指针成员 | `QStackedWidget* _pages` | 指向由 Qt 对象树管理的子控件 |
| 枚举 | `AppWindow::Page` | 给页面索引一个可读名字 |
| `std::optional` | `AppConfig::fromArguments()` 返回值 | 区分配置成功和配置失败 |
| CMake 代码生成 | AUTOMOC、AUTORCC、`qt_add_protobuf` | 生成 Qt 元对象、资源和协议代码 |

最需要适应的差异有两个：Qt 程序由事件循环长期驱动；很多堆对象由父子关系管理生命周期。

## 3. 程序启动的完整调用链

先建立全局顺序，再看每个概念：

```text
Windows 启动 im_qt_client.exe
        │
        ▼
main(argc, argv)
        │
        ├── 创建 QApplication
        │
        ├── QApplication::arguments()
        │        │
        │        ▼
        │   AppConfig::fromArguments()
        │        ├── 成功：得到合法 HTTP/WS 地址
        │        └── 失败：打印错误并退出
        │
        ├── ApplyClientStyle() 读取 :/styles/app.qss
        │
        ├── AppWindow(config)
        │        │
        │        └── QStackedWidget → Overview 页面 → 标签和布局
        │
        ├── window.show()
        │
        └── application.exec()
                 │
                 └── 持续处理鼠标、键盘、绘制和关闭事件
```

对应入口是 `client/qt/src/main.cpp`。建议暂时不要从某个 `QLabel` 开始逐行钻进去，否则容易失去整个程序的控制流。

## 4. `QApplication` 与事件循环

普通命令行程序通常按顺序执行到 `main()` 末尾就退出。GUI 程序不能这样做，因为它需要在用户操作发生时再响应：

- 鼠标移动或点击；
- 键盘输入；
- Windows 请求重绘窗口；
- 窗口被缩放或关闭；
- 后续网络请求完成、计时器超时等异步事件。

`QApplication` 代表整个 Widgets 应用。它必须先于任何 QWidget 创建，因为控件构造时需要访问应用级字体、主题、平台插件等状态。

当前入口的核心顺序是：

```cpp
QApplication application(argc, argv);
im::qt::AppWindow window(*config);
window.show();
return application.exec();
```

`show()` 只是把窗口标记为需要显示；真正持续接收并分发系统事件的是 `exec()`。因此执行到 `exec()` 后，程序不是卡住，而是在事件循环中等待工作。

用户关闭最后一个窗口后，Qt 默认让事件循环退出，`exec()` 返回。随后 `window` 和 `application` 这两个栈对象按 C++ 规则逆序析构。

## 5. Qt 父子对象树与内存管理

Qt 的 `QObject` 支持父子关系。大多数 Widgets 都间接继承 `QObject`。当父对象析构时，它会删除自己的子对象。

Qt-1 中最重要的所有权链是：

```text
AppWindow（栈对象）
└── _pages：QStackedWidget(this)
    └── overviewPage：QWidget(_pages)
        ├── QVBoxLayout(page)
        ├── title：QLabel(..., page)
        ├── description：QLabel(..., page)
        ├── endpointRow：QFrame(page)
        │   ├── QHBoxLayout(row)
        │   └── 两个 QLabel(row)
        └── nextStageHint：QLabel(..., page)
```

例如：

```cpp
_pages(new QStackedWidget(this))
```

这里的 `this` 是 `AppWindow`，所以 `_pages` 是窗口的子对象。窗口析构时会删除 `_pages`，页面容器再删除页面，页面再删除标签和布局。

因此 `_pages` 虽然是裸指针，却不是一个需要 `delete` 的拥有型裸指针。它只是方便当前类访问由 Qt 对象树拥有的控件。

要注意两个边界：

1. 只有确实设置了正确父对象的 `QObject` 才能依赖这种自动释放；
2. 不能再用 `std::unique_ptr` 同时拥有同一个子控件，否则可能形成双重释放。

布局的职责是计算控件位置和大小。把控件加入某个页面的布局后，控件最终仍由页面的 QObject 父子关系管理，而不是由布局替代整个生命周期规则。

## 6. `QMainWindow`、`QWidget`、布局与页面容器

### 6.1 `QWidget`

`QWidget` 是大多数可视控件的基础。一个空 `QWidget` 可以作为页面，也可以成为其他控件的容器。

Qt-1 的概览页就是：

```cpp
auto* page = new QWidget(_pages);
```

它现在只展示工程状态，后续真正的登录页会作为另一个页面加入容器，而不是把所有控件塞进同一个类。

### 6.2 `QMainWindow`

`QMainWindow` 是带中央区域、菜单栏、状态栏和工具栏槽位的顶层窗口。当前项目只使用中央区域：

```cpp
setCentralWidget(_pages);
```

以后主界面的菜单或状态栏需要扩展时，不必重写顶层窗口结构。

### 6.3 布局

`QVBoxLayout` 从上到下排列控件，`QHBoxLayout` 从左到右排列控件。它们根据窗口大小自动重新计算几何位置，比手写固定坐标更适合缩放和不同字体。

当前概览页使用纵向布局，地址行内部使用横向布局：

```text
页面 QVBoxLayout
├── 标题
├── 说明
├── HTTP 地址行 QHBoxLayout
├── WebSocket 地址行 QHBoxLayout
├── 可伸缩空白 addStretch()
└── 下一阶段提示
```

`addStretch()` 会优先占用剩余空间，所以底部提示会被推到页面下方。

### 6.4 `QStackedWidget`

`QStackedWidget` 可以装入多个页面，但一次只显示其中一个。它像一叠卡片：页面都存在，只把当前页放到最上面。

Qt-1 目前只有：

```cpp
enum class Page {
    Overview = 0,
};
```

`showPage()` 先校验枚举转换后的索引，再切换页面。测试还传入了非法的 `99`，确保错误页码不会破坏当前页面。

Qt-3 添加登录/注册页面时，这个容器才会出现第二张“卡片”。Qt-1 不提前创建空业务页面，是为了让每一阶段只增加真正能验收的代码。

## 7. `Q_OBJECT` 与 AUTOMOC

`AppWindow` 类中有一行：

```cpp
Q_OBJECT
```

Qt 在标准 C++ 之外提供运行时类型信息、信号槽、属性和对象名称等元对象能力。C++ 编译器本身不会自动生成这些信息，所以 Qt 使用 MOC（Meta-Object Compiler）扫描带 `Q_OBJECT` 的类，再生成额外的 C++ 文件参与编译。

项目没有手工运行 MOC。`qt_standard_project_setup()` 配合 CMake 的 AUTOMOC 完成：

```text
app_window.h 中出现 Q_OBJECT
        │
        ▼
CMake AUTOMOC 调用 moc
        │
        ▼
生成 moc_app_window.cpp 一类中间代码
        │
        ▼
与 app_window.cpp 一起编译链接
```

当前 `AppWindow` 尚未声明自定义信号或槽，所以从纯功能角度可以暂时不写 `Q_OBJECT`。本阶段保留它，是为了让正式工程尽早验证 AUTOMOC 链路，并为后续页面信号槽做好正确构建基础。

不要手工修改构建目录中的 `moc_*.cpp`；它们是生成代码，下次构建会被覆盖。

## 8. QRC、AUTORCC 与 QSS

`client.qrc` 是资源清单：

```xml
<qresource prefix="/">
    <file>styles/app.qss</file>
</qresource>
```

CMake 看到 `.qrc` 后，通过 AUTORCC 调用资源编译器，把 QSS 内容编进 EXE。运行时使用 `:/` 前缀访问：

```cpp
QFile style_file(QStringLiteral(":/styles/app.qss"));
```

这里不是 Windows 磁盘绝对路径。`:/styles/app.qss` 表示 Qt 资源系统里的虚拟路径，所以把 EXE 移到别的目录后仍然能读取基础样式。

QSS 类似简化的 CSS：

```text
QLabel#pageTitle
│      └── objectName 等于 pageTitle
└── 控件类型是 QLabel
```

代码中的 `setObjectName("pageTitle")` 既能让 QSS 精确选择控件，也能让测试通过 `findChild()` 查找对象。

二进制图片、图标以后也可以放进 QRC，但当前阶段只加入一份很小的样式文件。

## 9. 为什么 `AppConfig` 不继承 `QObject`

`AppConfig` 只保存两条经过校验的 `QUrl`，没有以下需求：

- 不发送信号；
- 不接收槽；
- 不需要父子对象树；
- 不需要动态属性或 Qt 元对象反射。

所以它是普通的 C++ 值类型，不应该为了“这是 Qt 项目”而盲目继承 `QObject`。

它的调用链是：

```text
QApplication::arguments()
        │
        ▼
AppConfig::fromArguments()
        │
        ├── QCommandLineParser 读取 --http-url / --websocket-url
        │
        └── AppConfig::fromUrls()
                 ├── validateHttpUrl()
                 ├── validateWebsocketUrl()
                 └── validateCommonUrl()
```

默认配置与服务器实际监听一致：

```text
http://127.0.0.1:9000
ws://127.0.0.1:9001/ws
```

配置不仅检查 `QUrl::isValid()`，还限制：

- HTTP 只能是 `http` 或 `https`；
- HTTP 基础地址不能提前包含业务路由；
- WebSocket 只能是 `ws` 或 `wss`；
- WebSocket 路径必须是服务器注册的 `/ws`；
- 两类地址都不能夹带用户名、密码、查询参数或片段。

`fromArguments()` 返回 `std::optional<AppConfig>`。有值代表配置成功；没有值代表程序不应该带着错误地址继续创建窗口，同时通过 `error_message` 告诉用户具体原因。

## 10. `QString`、`QStringLiteral` 与 `QUrl`

Qt 控件和 API 通常使用 `QString`，因为它直接支持 Unicode 和 Qt 的文本接口。当前中文界面文字写成：

```cpp
QStringLiteral("即时通讯客户端")
```

`QStringLiteral` 让编译器为固定字符串生成适合 Qt 的只读数据，避免每次运行到这里都重新做不必要的字符串转换。对于运行时输入，例如命令行地址，仍然使用正常的 `QString` 值。

`QUrl` 不只是一个字符串，它会把 scheme、host、port、path、query 等部分拆开。这样配置校验可以明确判断“协议错误”还是“路径错误”，后续 Qt-2 也可以安全地在 HTTP 基础地址后追加业务路由。

## 11. CMake 中的三个正式目标

当前 CMake 不是把所有代码堆进一个 EXE，而是拆成：

```text
im_qt_proto
    └── 9 份 .proto → Qt 自动生成 .qpb.h/.qpb.cpp

im_qt_client_core
    ├── AppConfig
    └── AppWindow

im_qt_client
    ├── main.cpp
    ├── client.qrc
    ├── 链接 im_qt_client_core
    └── 链接 im_qt_proto
```

拆开的原因是测试可以直接链接核心库和协议库，不必启动完整业务程序，也不需要复制实现代码。

Qt-1 只查找 `Protobuf`、`Widgets` 和测试开启时的 `Test`。Qt Network 会在 Qt-2 真正使用 HTTP 时再加入，Qt WebSockets 会等到 Qt-4。这体现“依赖随阶段引入”的项目规则。

## 12. 三组测试分别保护什么

### 12.1 `app_config_test.cpp`

覆盖：

- 默认端口与网关一致；
- 合法部署地址能够注入；
- HTTP 协议错误被拒绝；
- WebSocket 路径错误被拒绝；
- 拼错的命令行参数不会被静默忽略。

这是配置层的成功、失败和边界闭环。

### 12.2 `app_window_test.cpp`

覆盖：

- 窗口调用 `show()` 后确实可见；
- 对象树中存在页面容器和概览页；
- 注入地址显示在对应标签中；
- 合法页面能够切换，非法页码不会改变当前页面。

测试使用 `QT_QPA_PLATFORM=offscreen`，所以自动验收时不需要真的在屏幕上弹窗，但窗口逻辑仍然会运行。

### 12.3 `protocol_roundtrip_test.cpp`

覆盖：

- 用户名登录响应往返；
- WebSocket 鉴权请求往返；
- 个人资料请求及 optional Session 字段往返；
- 截断的登录响应必须反序列化失败。

Qt-1 还没有发送网络请求。这些测试只证明自动生成的客户端协议类已经能被正确构造、序列化和解析，为 Qt-2 的 HTTP 正文处理准备契约。

## 13. 推荐实际阅读顺序

第一次阅读不要要求自己记住所有 Qt 类，可以按下面顺序：

1. `client/qt/src/main.cpp`：只追踪程序启动顺序；
2. `client/qt/include/im/qt/app_config.h` 与 `src/app_config.cpp`：理解普通值类和失败返回；
3. `client/qt/include/im/qt/app_window.h`：先看类里有哪些能力和唯一成员 `_pages`；
4. `client/qt/src/app_window.cpp`：画出对象树和布局，不必背构造参数；
5. `client/qt/resources/client.qrc` 与 `styles/app.qss`：对应资源路径和 objectName；
6. `client/qt/CMakeLists.txt`：最后再看 AUTOMOC、AUTORCC 和三个目标怎样连接；
7. `client/qt/tests/`：用测试反查每个接口为什么存在。

如果第一次只能完整说明 `main → config → window → show → exec`，就已经达到第一遍阅读目标。对象树和构建生成链可以在第二遍补上。

## 14. 两道理解题

请先用自己的话回答，不要求术语完全准确：

1. `createOverviewPage()` 中使用了多次 `new QLabel(..., page)`，为什么 `AppWindow` 析构时不需要逐个手动 `delete` 这些标签？如果创建标签时没有正确父对象，会有什么风险？
2. `window.show()` 已经调用，为什么 `main()` 仍然必须进入 `application.exec()`？如果直接从 `main()` 返回，窗口会发生什么？

回答这两题后，就可以确认 Qt-1 最重要的两项基础——对象生命周期和事件循环——已经建立。随后再开始 Qt-2 的 HTTP 异步模型，会容易很多。
