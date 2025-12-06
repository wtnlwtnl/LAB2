# 可靠数据传输协议实现

## 项目简介

这是一个使用UDP数据报套接字实现的可靠数据传输协议，完成了计算机网络实验2的全部功能要求。

## 项目文件说明

| 文件名 | 功能描述 |
|--------|----------|
| `protocol.h` | 协议头文件，定义数据包结构、常量、拥塞控制器等 |
| `utils.h` | 工具函数声明 |
| `utils.cpp` | 工具函数实现（校验和、套接字操作、数据包创建等） |
| `sender.cpp` | 发送端程序（三次握手、文件发送、RENO拥塞控制、四次挥手） |
| `receiver.cpp` | 接收端程序（监听连接、接收文件、选择确认SACK） |
| `testfile_generator.cpp` | 测试文件生成器（生成指定大小的测试文件） |

## 实现的功能

1. **连接管理**：三次握手建立连接，四次挥手关闭连接
2. **差错检测**：使用16位校验和检测数据包损坏
3. **确认重传**：流水线发送 + 选择确认(SACK)
4. **流量控制**：使用固定大小的发送/接收窗口
5. **拥塞控制**：完整实现RENO算法（慢启动、拥塞避免、快速恢复）

## 编译方法

在Windows下使用g++编译：

```bash
# 编译发送端
g++ -o sender.exe sender.cpp utils.cpp -lws2_32

# 编译接收端
g++ -o receiver.exe receiver.cpp utils.cpp -lws2_32

# 编译测试文件生成器
g++ -o testfile_generator.exe testfile_generator.cpp
```

或者使用Visual Studio：
1. 创建空的Win32控制台项目
2. 添加源文件
3. 链接ws2_32.lib库
4. 编译运行

## 使用方法

### 第一步：生成测试文件

```bash
# 生成100KB的测试文件（默认）
testfile_generator.exe

# 生成1MB的测试文件
testfile_generator.exe -s 1024

# 生成10MB的测试文件
testfile_generator.exe -s 10240 -o bigfile.txt
```

### 第二步：启动接收端

**先启动接收端！**

```bash
# 使用默认参数
receiver.exe

# 指定窗口大小和输出文件
receiver.exe -w 32 -o output.txt

# 模拟10%丢包率
receiver.exe -loss 10
```

### 第三步：启动发送端

```bash
# 使用默认参数（发送testfile.txt到本机）
sender.exe

# 指定文件和窗口大小
sender.exe -f bigfile.txt -w 32

# 发送到其他IP
sender.exe -ip 192.168.1.100 -f test.txt

# 模拟10%丢包率
sender.exe -loss 10
```

## 命令行参数

### 发送端 (sender.exe)
- `-ip <IP地址>`：接收端IP地址（默认：127.0.0.1）
- `-f <文件名>`：要发送的文件（默认：testfile.txt）
- `-w <窗口大小>`：发送窗口大小，1-64（默认：16）
- `-loss <丢包率>`：模拟丢包率，0-100（默认：0）
- `-h`：显示帮助

### 接收端 (receiver.exe)
- `-o <文件名>`：输出文件名（默认：received_file.txt）
- `-w <窗口大小>`：接收窗口大小，1-64（默认：16）
- `-loss <丢包率>`：模拟丢包率，0-100（默认：0）
- `-h`：显示帮助

### 测试文件生成器 (testfile_generator.exe)
- `-o <文件名>`：输出文件名（默认：testfile.txt）
- `-s <大小KB>`：文件大小，单位KB（默认：100）
- `-h`：显示帮助

## 功能验证

### 1. 验证基本传输
```bash
# 终端1
receiver.exe

# 终端2
testfile_generator.exe -s 100
sender.exe
```
成功后比较 `testfile.txt` 和 `received_file.txt` 是否一致。

### 2. 验证不同窗口大小的影响
```bash
# 小窗口测试
receiver.exe -w 4
sender.exe -w 4

# 大窗口测试
receiver.exe -w 32
sender.exe -w 32
```
观察传输时间和吞吐率的变化。

### 3. 验证丢包重传
```bash
# 模拟10%丢包
receiver.exe -loss 10
sender.exe -loss 10
```
观察重传次数和拥塞控制状态变化。

### 4. 验证大文件传输
```bash
testfile_generator.exe -s 10240 -o bigfile.txt
receiver.exe -o received_big.txt
sender.exe -f bigfile.txt
```

## 验证文件一致性

Windows下可用fc命令比较：
```bash
fc testfile.txt received_file.txt
```

如果文件一致，会显示"FC: 找不到差异"。

## 注意事项

1. **必须先启动接收端**，再启动发送端
2. 默认端口：发送端8888，接收端9999
3. 如果端口被占用，需要修改protocol.h中的端口常量
4. 本程序仅在Windows下运行

## 输出说明

程序运行时会输出详细的状态信息：
- `[握手]`：连接建立相关信息
- `[发送]`/`[收到]`：数据包发送/接收信息
- `[拥塞控制]`：拥塞窗口和状态变化
- `[重传]`：超时或快速重传信息
- `[挥手]`：连接关闭信息
- 最后会显示统计信息（传输量、吞吐率等）
