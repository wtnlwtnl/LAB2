/**
 * protocol.h - 可靠数据传输协议头文件
 * 定义协议常量、数据包结构、标志位等
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <map>
#include <ctime>
#include <chrono>
#include <algorithm>

#pragma comment(lib, "ws2_32.lib")

// ==================== 协议常量定义 ====================

// 端口配置
const int SENDER_PORT = 8888;
const int RECEIVER_PORT = 9999;
const int ROUTER_PORT = 8889; // Router 监听端口

// 数据包大小限制
const int MAX_DATA_SIZE = 1024;                    // 最大数据负载大小
const int HEADER_SIZE = 20;                        // 协议头大小
const int MAX_PACKET_SIZE = MAX_DATA_SIZE + HEADER_SIZE;  // 最大数据包大小

// 窗口和缓冲区
const int DEFAULT_WINDOW_SIZE = 16;                // 默认窗口大小
const int MAX_WINDOW_SIZE = 64;                    // 最大窗口大小
const int MAX_SEQ_NUM = 65536;                     // 最大序列号 (2^16)

// 超时设置 (毫秒)
const int TIMEOUT_MS = 500;                        // 重传超时时间
const int CONNECTION_TIMEOUT_MS = 3000;            // 连接超时时间
const int MAX_RETRIES = 10;                        // 最大重试次数

// 拥塞控制参数
const int INITIAL_CWND = 1;                        // 初始拥塞窗口
const int INITIAL_SSTHRESH = 32;                   // 初始慢启动阈值

// 模拟丢包率 (0-100, 设为0表示不丢包)
extern int LOSS_RATE;

// ==================== 数据包标志位定义 ====================

// 标志位掩码
const uint8_t FLAG_SYN  = 0x01;    // 同步标志 (建立连接)
const uint8_t FLAG_ACK  = 0x02;    // 确认标志
const uint8_t FLAG_FIN  = 0x04;    // 结束标志 (关闭连接)
const uint8_t FLAG_DATA = 0x08;    // 数据标志
const uint8_t FLAG_SACK = 0x10;    // 选择确认标志

// ==================== 数据包结构定义 ====================

#pragma pack(push, 1)  // 确保结构体紧凑排列

/**
 * 协议数据包头部结构
 * 总大小: 20字节
 */
struct PacketHeader {
    uint32_t seq_num;      // 序列号 (4字节)
    uint32_t ack_num;      // 确认号 (4字节)
    uint16_t data_len;     // 数据长度 (2字节)
    uint16_t window_size;  // 窗口大小 (2字节)
    uint8_t  flags;        // 标志位 (1字节)
    uint8_t  reserved;     // 保留字段 (1字节)
    uint16_t checksum;     // 校验和 (2字节)
    uint32_t sack_bits;    // SACK位图 (4字节) - 用于选择确认
};

/**
 * 完整数据包结构
 */
struct Packet {
    PacketHeader header;
    char data[MAX_DATA_SIZE];
    
    // 构造函数
    Packet() {
        memset(this, 0, sizeof(Packet));
    }
};

#pragma pack(pop)

// ==================== 拥塞控制状态 ====================

enum CongestionState {
    SLOW_START,        // 慢启动阶段
    CONGESTION_AVOID,  // 拥塞避免阶段
    FAST_RECOVERY      // 快速恢复阶段
};

/**
 * 拥塞控制器 - 实现RENO算法
 */
class CongestionController {
public:
    double cwnd;               // 拥塞窗口
    int ssthresh;              // 慢启动阈值
    CongestionState state;     // 当前状态
    int dup_ack_count;         // 重复ACK计数
    
    CongestionController() {
        reset();
    }
    
    void reset() {
        cwnd = INITIAL_CWND;
        ssthresh = INITIAL_SSTHRESH;
        state = SLOW_START;
        dup_ack_count = 0;
    }
    
    // 获取有效窗口大小 (取拥塞窗口和接收窗口的较小值)
    int getEffectiveWindow(int recv_window) {
        return std::min((int)cwnd, recv_window);
    }
    
    // 收到新ACK时调用
    void onNewAck() {
        dup_ack_count = 0;
        
        switch (state) {
            case SLOW_START:
                cwnd += 1.0;  // 指数增长
                if (cwnd >= ssthresh) {
                    state = CONGESTION_AVOID;
                    std::cout << "[拥塞控制] 进入拥塞避免阶段, cwnd=" << cwnd << std::endl;
                }
                break;
                
            case CONGESTION_AVOID:
                cwnd += 1.0 / cwnd;  // 线性增长
                break;
                
            case FAST_RECOVERY:
                // 快速恢复结束，进入拥塞避免
                cwnd = ssthresh;
                state = CONGESTION_AVOID;
                std::cout << "[拥塞控制] 退出快速恢复, cwnd=" << cwnd << std::endl;
                break;
        }
    }
    
    // 收到重复ACK时调用
    bool onDupAck() {
        dup_ack_count++;
        
        if (state == FAST_RECOVERY) {
            cwnd += 1.0;  // 快速恢复期间，每个重复ACK增加cwnd
            return false;
        }
        
        if (dup_ack_count == 3) {
            // 三次重复ACK，触发快速重传和快速恢复
            ssthresh = std::max((int)(cwnd / 2), 2);
            cwnd = ssthresh + 3;
            state = FAST_RECOVERY;
            std::cout << "[拥塞控制] 3次重复ACK, 进入快速恢复, ssthresh=" 
                      << ssthresh << ", cwnd=" << cwnd << std::endl;
            return true;  // 返回true表示需要快速重传
        }
        
        return false;
    }
    
    // 发生超时时调用
    void onTimeout() {
        ssthresh = std::max((int)(cwnd / 2), 2);
        cwnd = INITIAL_CWND;
        state = SLOW_START;
        dup_ack_count = 0;
        std::cout << "[拥塞控制] 超时! 进入慢启动, ssthresh=" << ssthresh 
                  << ", cwnd=" << cwnd << std::endl;
    }
    
    // 获取状态字符串
    const char* getStateString() {
        switch (state) {
            case SLOW_START: return "慢启动";
            case CONGESTION_AVOID: return "拥塞避免";
            case FAST_RECOVERY: return "快速恢复";
            default: return "未知";
        }
    }
};

// ==================== 发送窗口中的数据包信息 ====================

struct SendPacketInfo {
    Packet packet;
    std::chrono::steady_clock::time_point send_time;
    bool acked;
    int retries;
    
    SendPacketInfo() : acked(false), retries(0) {}
};

// ==================== 接收缓冲区槽位 ====================

struct RecvBufferSlot {
    Packet packet;
    bool received;
    
    RecvBufferSlot() : received(false) {}
};

#endif // PROTOCOL_H
