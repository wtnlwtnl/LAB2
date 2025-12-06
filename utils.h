/**
 * utils.h - 工具函数头文件
 * 包含校验和计算、网络初始化等公共函数声明
 */

#ifndef UTILS_H
#define UTILS_H

#include "protocol.h"

// ==================== 函数声明 ====================

/**
 * 初始化Winsock库
 * @return 成功返回true，失败返回false
 */
bool initWinsock();

/**
 * 清理Winsock库
 */
void cleanupWinsock();

/**
 * 创建UDP套接字
 * @return 套接字描述符，失败返回INVALID_SOCKET
 */
SOCKET createUDPSocket();

/**
 * 绑定套接字到指定端口
 * @param sock 套接字
 * @param port 端口号
 * @return 成功返回true，失败返回false
 */
bool bindSocket(SOCKET sock, int port);

/**
 * 设置套接字为非阻塞模式
 * @param sock 套接字
 * @return 成功返回true，失败返回false
 */
bool setNonBlocking(SOCKET sock);

/**
 * 设置套接字接收超时
 * @param sock 套接字
 * @param timeout_ms 超时时间(毫秒)
 * @return 成功返回true，失败返回false
 */
bool setRecvTimeout(SOCKET sock, int timeout_ms);

/**
 * 计算校验和
 * @param data 数据指针
 * @param len 数据长度
 * @return 16位校验和
 */
uint16_t calculateChecksum(const void* data, int len);

/**
 * 计算整个数据包的校验和
 * @param pkt 数据包指针
 * @return 16位校验和
 */
uint16_t calculatePacketChecksum(const Packet* pkt);

/**
 * 验证数据包校验和
 * @param pkt 数据包指针
 * @return 校验通过返回true，否则返回false
 */
bool verifyChecksum(const Packet* pkt);

/**
 * 设置数据包校验和
 * @param pkt 数据包指针
 */
void setChecksum(Packet* pkt);

/**
 * 创建SYN数据包
 * @param pkt 数据包指针
 * @param seq_num 序列号
 * @param window_size 窗口大小
 */
void createSynPacket(Packet* pkt, uint32_t seq_num, uint16_t window_size);

/**
 * 创建SYN-ACK数据包
 * @param pkt 数据包指针
 * @param seq_num 序列号
 * @param ack_num 确认号
 * @param window_size 窗口大小
 */
void createSynAckPacket(Packet* pkt, uint32_t seq_num, uint32_t ack_num, uint16_t window_size);

/**
 * 创建ACK数据包
 * @param pkt 数据包指针
 * @param ack_num 确认号
 * @param window_size 窗口大小
 * @param sack_bits SACK位图 (可选)
 */
void createAckPacket(Packet* pkt, uint32_t ack_num, uint16_t window_size, uint32_t sack_bits = 0);

/**
 * 创建数据包
 * @param pkt 数据包指针
 * @param seq_num 序列号
 * @param data 数据指针
 * @param data_len 数据长度
 * @param window_size 窗口大小
 */
void createDataPacket(Packet* pkt, uint32_t seq_num, const char* data, uint16_t data_len, uint16_t window_size);

/**
 * 创建FIN数据包
 * @param pkt 数据包指针
 * @param seq_num 序列号
 */
void createFinPacket(Packet* pkt, uint32_t seq_num);

/**
 * 创建FIN-ACK数据包
 * @param pkt 数据包指针
 * @param seq_num 序列号
 * @param ack_num 确认号
 */
void createFinAckPacket(Packet* pkt, uint32_t seq_num, uint32_t ack_num);

/**
 * 打印数据包信息 (用于调试)
 * @param pkt 数据包指针
 * @param prefix 前缀字符串
 */
void printPacketInfo(const Packet* pkt, const char* prefix);

/**
 * 模拟丢包
 * @return 如果应该丢弃返回true
 */
bool simulateLoss();

/**
 * 获取当前时间戳字符串
 * @return 时间戳字符串
 */
std::string getCurrentTimeString();

/**
 * 计算经过的时间(毫秒)
 * @param start 开始时间点
 * @return 经过的毫秒数
 */
long long getElapsedMs(std::chrono::steady_clock::time_point start);

/**
 * 格式化字节数为可读字符串
 * @param bytes 字节数
 * @return 格式化后的字符串
 */
std::string formatBytes(long long bytes);

/**
 * 格式化速率为可读字符串
 * @param bytes_per_sec 每秒字节数
 * @return 格式化后的字符串
 */
std::string formatSpeed(double bytes_per_sec);

#endif // UTILS_H
