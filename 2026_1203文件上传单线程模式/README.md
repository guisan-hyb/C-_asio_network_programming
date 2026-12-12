# 单线程文件上传教学 Demo

一个用于学习 TCP、Boost.Asio、Qt 网络编程和文件分块上传的教学项目。

当前版本已经完成客户端与服务端联调，支持：

- Qt 6 客户端选择、分块和上传文件；
- 客户端计算文件 MD5 并显示上传进度；
- 自定义 6 字节二进制消息头；
- JSON 包体和 Base64 文件块；
- Boost.Asio 服务端异步接收和管理连接；
- 业务消息队列和逻辑工作线程；
- 服务端分块状态管理、顺序校验和累计大小校验；
- `.part` 临时文件落盘；
- 上传完整后重命名为最终文件；
- Echo 测试通信和上传状态查询消息。

## 目录结构

```text
Common/    两端共享的消息 ID、包长和错误码
Client/    Qt Widgets 客户端
Server/    Boost.Asio 文件上传服务端
开发文档/  问题复盘与开发总结
```

## 处理模型

网络 I/O 使用 Boost.Asio `AsioIOServicePool` 处理连接和收发。每个完整消息被封装为 `LogicNode`，投递到 `LogicSystem` 的任务队列，再由单个业务工作线程按 FIFO 顺序处理。

```text
Asio I/O 线程
    → 读取 6 字节包头
    → 按 body_len 读取完整包体
    → 构造 LogicNode
    → PostMsgToQue()
    → 单业务工作线程
    → 按 msg_id 分发处理
```

因此，本项目更准确的模型是：

```text
多个 Asio I/O 线程 + 单业务逻辑工作线程
```

## 上传链路

```text
MainWindow
    → ClientController
    → 计算 MD5、按 2 KB 分块、组装 JSON
    → TcpClient
    → 添加 6 字节包头
    → QTcpSocket
    → TCP
    → CSession
    → LogicSystem 任务队列
    → Base64 解码
    → 写入 .part
    → 校验 seq、trans_size 和最终文件大小
    → 重命名为最终文件
    → ID_UPLOAD_FILE_RSP
    → LogicWorker
    → ClientController
    → MainWindow 更新进度
```

## 网络协议

每个 TCP 帧由固定包头和 JSON 包体组成：

```text
+----------------+------------------+-----------------------+
| msg_id  2 字节 | body_len 4 字节  | JSON body，body_len B |
+----------------+------------------+-----------------------+
```

`msg_id` 和 `body_len` 使用大端序。服务端先准确读取 6 字节，再根据 `body_len` 读取完整包体。

当前消息类型：

| 消息 ID | 值 | 方向 | 含义 |
|---|---:|---|---|
| `ID_TEST_MSG_REQ` | 1001 | 客户端 → 服务端 | Echo 测试请求 |
| `ID_TEST_MSG_RSP` | 1002 | 服务端 → 客户端 | Echo 测试响应 |
| `ID_UPLOAD_FILE_REQ` | 1003 | 客户端 → 服务端 | 上传文件分块 |
| `ID_UPLOAD_FILE_RSP` | 1004 | 服务端 → 客户端 | 上传进度或结果 |
| `ID_SYNC_FILE_REQ` | 1005 | 客户端 → 服务端 | 查询上传状态 |
| `ID_SYNC_FILE_RSP` | 1006 | 服务端 → 客户端 | 返回上传状态 |

### 上传请求示例

```json
{
  "md5": "whole-file-md5",
  "name": "example.bin",
  "seq": 1,
  "trans_size": 2048,
  "total_size": 10000,
  "last": 0,
  "last_seq": 5,
  "data": "base64-encoded-chunk"
}
```

- `seq` 从 1 开始，服务端要求分块连续。
- `trans_size` 是包含当前块在内的累计原始字节数。
- `data` 是文件块的 Base64 表示，Base64 会带来约 33% 的大小膨胀。
- 当前单块大小为 2048 字节，单帧包体上限为 4096 字节。

## 文件存储

服务端配置位于 `Server/config/config.ini`：

```ini
[Server]
Host=0.0.0.0
Port=8080
Backlog=128

[Storage]
UploadPath=uploads
```

构建后，CMake 会把配置复制到：

```text
out/build/windows-x64-debug/bin/config/config.ini
```

`UploadPath` 的相对路径以 `ft_server.exe` 所在目录为基准。默认上传目录为：

```text
out/build/windows-x64-debug/bin/uploads/
```

最终文件名格式：

```text
<小写MD5>_<安全原文件名>
```

例如：

```text
0123456789abcdef0123456789abcdef_image.png
```

上传过程中使用独立临时文件：

```text
0123456789abcdef0123456789abcdef_image.png.part
```

只有全部内容写入且文件大小校验通过后，`.part` 才会重命名为最终文件。这样可以避免上传中断后，残缺文件被误认为完整文件。

## 环境要求

- CMake 3.25+
- Visual Studio 2022 或等价的 C++20 编译器
- vcpkg 中的 Boost 和 nlohmann-json
- Qt 6.5+

当前 `CMakePresets.json` 使用本机路径：

- vcpkg：`C:/vcpkg`
- Qt：`C:/Qt/6.11.0/msvc2022_64`

更换开发环境后需要调整这两个路径。

## 构建

```powershell
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
```

Release 构建：

```powershell
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
```

Debug 构建产物：

```text
out/build/windows-x64-debug/bin/ft_client.exe
out/build/windows-x64-debug/bin/ft_server.exe
```

## 运行

先启动服务端：

```powershell
.\out\build\windows-x64-debug\bin\ft_server.exe
```

再启动客户端：

```powershell
.\out\build\windows-x64-debug\bin\ft_client.exe
```

客户端默认连接：

```text
127.0.0.1:8080
```

如果客户端在 IDE 外运行提示缺少 Qt DLL，需要将 Qt 的 `bin` 目录加入 `PATH`，或对构建产物运行 `windeployqt`。

## 客户端调用链

`MainWindow` 发出以下请求信号：

```cpp
void connectRequested(const QString& host, quint16 port);
void uploadRequested(const QString& filePath);
void echoRequested();
```

响应链路：

```text
TcpClient::sig_logic_process
    → LogicMgr::sig_logic_process
    → LogicWorker
    → LogicMgr::sig_trans_size / sig_upload_finished
    → ClientController
    → MainWindow
```

UI 不直接处理消息 ID、JSON、包头和文件分块。

## 关键文件

| 文件 | 作用 |
|---|---|
| `Common/include/const.h` | 消息 ID、包头长度、分块大小和错误码 |
| `Client/src/ClientController.cpp` | MD5、分块、JSON 组装和上传控制 |
| `Client/src/TcpClient.cpp` | TCP 连接、发送队列和消息拆包 |
| `Client/src/LogicMgr.cpp` | 服务端响应解析 |
| `Server/src/CSession.cpp` | 精确读取网络帧并投递任务 |
| `Server/src/LogicSystem.cpp` | Echo、上传和状态查询业务 |
| `Server/src/ConfigMgr.cpp` | 配置读取和上传根目录解析 |
| `Server/src/UploadPath.cpp` | MD5 校验、安全文件名和临时路径 |

## 已知边界

当前版本面向教学和单文件上传演示，尚未实现：

- 服务端重新计算 MD5/SHA-256 并与客户端值比较；
- 基于 `.part` 的完整断点续传；
- 客户端发送窗口和背压；
- 空文件上传；
- 超过约 2 GB 的大文件（当前大小字段使用 `int`）；
- 多客户端并发上传的完整压力测试；
- 自动化协议和集成测试。

此外，服务端当前在最终重命名前会删除已存在的同名最终文件。生产场景应进一步设计安全替换、版本化或重复文件处理策略。

## 开发文档

完整的需求演进、协议说明、问题定位、联调记录和后续优化建议见：

- [文件上传单线程模式开发与联调总结](开发文档/文件上传单线程模式开发与联调总结.md)
- [编码与临时对象问题总结](开发文档/编码与临时对象问题总结.md)
