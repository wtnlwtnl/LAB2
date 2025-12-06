/**
 * receiver.cpp - 接收端实现
 * 功能：监听连接、接收文件、选择确认(SACK)、流量控制、关闭连接
 */

#include "utils.h"
#include <map>
#include <set>

// ==================== 全局变量 ====================

SOCKET g_socket = INVALID_SOCKET;
sockaddr_in g_sender_addr;
int g_sender_addr_len = sizeof(g_sender_addr);
bool g_sender_known = false;

// 接收端状态
uint32_t g_expected_seq = 0;           // 期望接收的序列号
int g_window_size = DEFAULT_WINDOW_SIZE;  // 窗口大小

// 接收缓冲区 (用于乱序数据包)
std::map<uint32_t, RecvBufferSlot> g_recv_buffer;

// 输出文件
std::ofstream g_output_file;

// 统计信息
long long g_total_bytes_received = 0;
long long g_total_packets_received = 0;
long long g_out_of_order_packets = 0;

// ==================== 函数声明 ====================

bool waitForConnection();
bool receiveFile(const char* output_filename);
bool handleCloseConnection();
void handleDataPacket(const Packet& pkt);
void sendAck(uint32_t ack_num, uint32_t sack_bits = 0);
void writeBufferedData();
uint32_t generateSackBits();

// ==================== 主函数 ====================

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(65001);
    std::cout << "========================================" << std::endl;
    std::cout << "      可靠数据传输协议 - 接收端" << std::endl;
    std::cout << "========================================" << std::endl;
    
    // 解析命令行参数
    std::string output_filename = "received_file.txt";
    int window_size = DEFAULT_WINDOW_SIZE;
    int loss_rate = 0;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            output_filename = argv[++i];
        } else if (arg == "-w" && i + 1 < argc) {
            window_size = atoi(argv[++i]);
            if (window_size <= 0 || window_size > MAX_WINDOW_SIZE) {
                window_size = DEFAULT_WINDOW_SIZE;
            }
        } else if (arg == "-loss" && i + 1 < argc) {
            loss_rate = atoi(argv[++i]);
            if (loss_rate < 0) loss_rate = 0;
            if (loss_rate > 100) loss_rate = 100;
        } else if (arg == "-h" || arg == "--help") {
            std::cout << "用法: receiver.exe [选项]" << std::endl;
            std::cout << "选项:" << std::endl;
            std::cout << "  -o <文件名>     输出文件名 (默认: received_file.txt)" << std::endl;
            std::cout << "  -w <窗口大小>   接收窗口大小 (默认: 16)" << std::endl;
            std::cout << "  -loss <丢包率>  模拟丢包率(0-100) (默认: 0)" << std::endl;
            std::cout << "  -h, --help      显示帮助信息" << std::endl;
            return 0;
        }
    }
    
    g_window_size = window_size;
    LOSS_RATE = loss_rate;
    
    std::cout << std::endl;
    std::cout << "[配置信息]" << std::endl;
    std::cout << "  监听端口: " << RECEIVER_PORT << std::endl;
    std::cout << "  输出文件: " << output_filename << std::endl;
    std::cout << "  窗口大小: " << window_size << std::endl;
    std::cout << "  模拟丢包率: " << loss_rate << "%" << std::endl;
    std::cout << std::endl;
    
    // 初始化随机数种子
    srand((unsigned int)time(NULL));
    
    // 初始化Winsock
    if (!initWinsock()) {
        return -1;
    }
    
    // 创建UDP套接字
    g_socket = createUDPSocket();
    if (g_socket == INVALID_SOCKET) {
        cleanupWinsock();
        return -1;
    }
    
    // 绑定本地端口
    if (!bindSocket(g_socket, RECEIVER_PORT)) {
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    
    // 设置接收超时
    setRecvTimeout(g_socket, CONNECTION_TIMEOUT_MS);
    
    // 等待连接
    std::cout << "[阶段1] 等待发送端连接..." << std::endl;
    if (!waitForConnection()) {
        std::cerr << "[错误] 等待连接失败" << std::endl;
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    std::cout << "[阶段1] 连接建立成功!" << std::endl << std::endl;
    
    // 接收文件
    std::cout << "[阶段2] 开始接收文件..." << std::endl;
    auto start_time = std::chrono::steady_clock::now();
    
    if (!receiveFile(output_filename.c_str())) {
        std::cerr << "[错误] 文件接收失败" << std::endl;
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    
    auto end_time = std::chrono::steady_clock::now();
    long long duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_time - start_time).count();
    
    std::cout << "[阶段2] 文件接收完成!" << std::endl << std::endl;
    
    // 显示统计信息
    std::cout << "========================================" << std::endl;
    std::cout << "           接收统计信息" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  接收数据量: " << formatBytes(g_total_bytes_received) << std::endl;
    std::cout << "  接收数据包: " << g_total_packets_received << " 个" << std::endl;
    std::cout << "  乱序数据包: " << g_out_of_order_packets << " 个" << std::endl;
    std::cout << "  接收时间: " << duration_ms / 1000.0 << " 秒" << std::endl;
    if (duration_ms > 0) {
        double throughput = (g_total_bytes_received * 1000.0) / duration_ms;
        std::cout << "  平均吞吐率: " << formatSpeed(throughput) << std::endl;
    }
    std::cout << "  输出文件: " << output_filename << std::endl;
    std::cout << "========================================" << std::endl;
    
    // 清理
    closesocket(g_socket);
    cleanupWinsock();
    
    std::cout << std::endl << "按任意键退出..." << std::endl;
    getchar();
    
    return 0;
}

// ==================== 等待连接 (三次握手) ====================

bool waitForConnection() {
    Packet recv_pkt;
    
    while (true) {
        sockaddr_in from_addr;
        int from_len = sizeof(from_addr);
        
        int recv_len = recvfrom(g_socket, (char*)&recv_pkt, sizeof(Packet), 0,
                                (sockaddr*)&from_addr, &from_len);
        
        if (recv_len > 0) {
            // 验证校验和
            if (!verifyChecksum(&recv_pkt)) {
                std::cout << "[握手] 收到损坏的数据包，忽略" << std::endl;
                continue;
            }
            
            // 检查是否是SYN
            if (recv_pkt.header.flags == FLAG_SYN) {
                std::cout << "[握手] 收到SYN, seq=" << recv_pkt.header.seq_num 
                          << ", 对方窗口=" << recv_pkt.header.window_size << std::endl;
                
                // 记录发送端地址
                g_sender_addr = from_addr;
                g_sender_known = true;
                
                // 初始化期望序列号
                g_expected_seq = recv_pkt.header.seq_num + 1;
                
                // 发送SYN-ACK
                uint32_t my_seq = rand() % 10000;
                Packet syn_ack_pkt;
                createSynAckPacket(&syn_ack_pkt, my_seq, g_expected_seq, g_window_size);
                
                std::cout << "[握手] 发送SYN-ACK, seq=" << my_seq 
                          << ", ack=" << g_expected_seq << std::endl;
                
                sendto(g_socket, (char*)&syn_ack_pkt, HEADER_SIZE, 0,
                       (sockaddr*)&g_sender_addr, g_sender_addr_len);
                
                // 等待ACK
                setRecvTimeout(g_socket, TIMEOUT_MS);
                
                recv_len = recvfrom(g_socket, (char*)&recv_pkt, sizeof(Packet), 0,
                                    (sockaddr*)&from_addr, &from_len);
                
                if (recv_len > 0 && verifyChecksum(&recv_pkt)) {
                    if ((recv_pkt.header.flags & FLAG_ACK) && 
                        recv_pkt.header.ack_num == my_seq + 1) {
                        std::cout << "[握手] 收到ACK, 连接建立完成" << std::endl;
                        return true;
                    }
                }
                
                // 重新等待，可能是ACK丢失，发送端会重新发送SYN
                std::cout << "[握手] 等待ACK超时，继续等待SYN" << std::endl;
                setRecvTimeout(g_socket, CONNECTION_TIMEOUT_MS);
            }
        } else {
            // 超时
            std::cout << "[握手] 等待连接超时..." << std::endl;
        }
    }
    
    return false;
}

// ==================== 发送ACK ====================

void sendAck(uint32_t ack_num, uint32_t sack_bits) {
    Packet ack_pkt;
    createAckPacket(&ack_pkt, ack_num, g_window_size, sack_bits);
    
    // 模拟丢包
    if (simulateLoss()) {
        std::cout << "[模拟] 丢弃发送ACK, ack=" << ack_num << std::endl;
        return;
    }
    
    sendto(g_socket, (char*)&ack_pkt, HEADER_SIZE, 0,
           (sockaddr*)&g_sender_addr, g_sender_addr_len);
    
    std::cout << "[发送] ACK=" << ack_num;
    if (sack_bits != 0) {
        std::cout << ", SACK_bits=0x" << std::hex << sack_bits << std::dec;
    }
    std::cout << std::endl;
}

// ==================== 生成SACK位图 ====================

uint32_t generateSackBits() {
    uint32_t sack_bits = 0;
    
    // 遍历接收缓冲区，生成SACK位图
    // 位图表示从 expected_seq 开始的32个序列号中哪些已经收到
    for (auto& pair : g_recv_buffer) {
        uint32_t seq = pair.first;
        if (seq >= g_expected_seq && seq < g_expected_seq + 32) {
            if (pair.second.received) {
                sack_bits |= (1 << (seq - g_expected_seq));
            }
        }
    }
    
    return sack_bits;
}

// ==================== 写入缓冲的数据 ====================

void writeBufferedData() {
    // 按顺序写入连续的数据包
    while (true) {
        auto it = g_recv_buffer.find(g_expected_seq);
        if (it != g_recv_buffer.end() && it->second.received) {
            // 写入文件
            if (g_output_file.is_open() && it->second.packet.header.data_len > 0) {
                g_output_file.write(it->second.packet.data, 
                                   it->second.packet.header.data_len);
            }
            
            // 更新统计
            g_total_bytes_received += it->second.packet.header.data_len;
            
            // 移除已处理的数据包
            g_recv_buffer.erase(it);
            
            // 更新期望序列号
            g_expected_seq++;
        } else {
            break;
        }
    }
}

// ==================== 处理数据包 ====================

void handleDataPacket(const Packet& pkt) {
    uint32_t seq_num = pkt.header.seq_num;
    
    std::cout << "[收到] DATA seq=" << seq_num 
              << ", len=" << pkt.header.data_len << std::endl;
    
    g_total_packets_received++;
    
    // 检查是否在接收窗口内
    if (seq_num < g_expected_seq) {
        // 已经收到过，发送重复ACK
        std::cout << "[重复] seq=" << seq_num << " 已接收，发送重复ACK" << std::endl;
        sendAck(g_expected_seq, generateSackBits());
        return;
    }
    
    if (seq_num >= g_expected_seq + g_window_size) {
        // 超出窗口，忽略
        std::cout << "[丢弃] seq=" << seq_num << " 超出接收窗口" << std::endl;
        return;
    }
    
    // 检查是否是期望的序列号
    if (seq_num == g_expected_seq) {
        // 按序到达
        // 先保存到缓冲区
        RecvBufferSlot slot;
        slot.packet = pkt;
        slot.received = true;
        g_recv_buffer[seq_num] = slot;
        
        // 写入连续的数据
        writeBufferedData();
        
        // 发送ACK
        sendAck(g_expected_seq, generateSackBits());
    } else {
        // 乱序到达
        g_out_of_order_packets++;
        
        std::cout << "[乱序] 期望seq=" << g_expected_seq 
                  << ", 收到seq=" << seq_num << std::endl;
        
        // 保存到缓冲区
        RecvBufferSlot slot;
        slot.packet = pkt;
        slot.received = true;
        g_recv_buffer[seq_num] = slot;
        
        // 发送带SACK的ACK
        sendAck(g_expected_seq, generateSackBits());
    }
}

// ==================== 接收文件 ====================

bool receiveFile(const char* output_filename) {
    // 打开输出文件
    g_output_file.open(output_filename, std::ios::binary);
    if (!g_output_file.is_open()) {
        std::cerr << "[错误] 无法创建输出文件: " << output_filename << std::endl;
        return false;
    }
    
    // 设置接收超时
    setRecvTimeout(g_socket, TIMEOUT_MS);
    
    Packet recv_pkt;
    int idle_count = 0;
    const int MAX_IDLE = 30;  // 最大空闲次数
    
    while (idle_count < MAX_IDLE) {
        sockaddr_in from_addr;
        int from_len = sizeof(from_addr);
        
        int recv_len = recvfrom(g_socket, (char*)&recv_pkt, sizeof(Packet), 0,
                                (sockaddr*)&from_addr, &from_len);
        
        if (recv_len > 0) {
            idle_count = 0;  // 重置空闲计数
            
            // 验证校验和
            if (!verifyChecksum(&recv_pkt)) {
                std::cout << "[警告] 收到损坏的数据包，忽略" << std::endl;
                continue;
            }
            
            // 模拟数据包丢失
            if (simulateLoss()) {
                std::cout << "[模拟] 丢弃收到的数据包, seq=" 
                          << recv_pkt.header.seq_num << std::endl;
                continue;
            }
            
            // 根据标志位处理
            if (recv_pkt.header.flags & FLAG_DATA) {
                handleDataPacket(recv_pkt);
            } else if (recv_pkt.header.flags & FLAG_FIN) {
                // 收到FIN，开始关闭连接
                std::cout << "[挥手] 收到FIN" << std::endl;
                
                // 写入剩余的缓冲数据
                writeBufferedData();
                
                // 关闭输出文件
                g_output_file.close();
                
                // 处理连接关闭
                handleCloseConnection();
                
                return true;
            }
        } else {
            idle_count++;
            if (idle_count % 10 == 0) {
                std::cout << "[等待] 等待数据包... (" << idle_count << "/" << MAX_IDLE << ")" << std::endl;
            }
        }
    }
    
    // 超时，写入已接收的数据
    writeBufferedData();
    g_output_file.close();
    
    std::cout << "[警告] 接收超时，可能数据不完整" << std::endl;
    return true;
}

// ==================== 处理连接关闭 (四次挥手) ====================

bool handleCloseConnection() {
    Packet recv_pkt;
    
    // 发送FIN-ACK
    uint32_t my_seq = g_expected_seq;
    Packet fin_ack_pkt;
    createFinAckPacket(&fin_ack_pkt, my_seq, g_expected_seq);
    
    std::cout << "[挥手] 发送FIN-ACK" << std::endl;
    
    sendto(g_socket, (char*)&fin_ack_pkt, HEADER_SIZE, 0,
           (sockaddr*)&g_sender_addr, g_sender_addr_len);
    
    // 等待最终ACK (可选，因为可能丢失)
    setRecvTimeout(g_socket, TIMEOUT_MS * 2);
    
    sockaddr_in from_addr;
    int from_len = sizeof(from_addr);
    
    int recv_len = recvfrom(g_socket, (char*)&recv_pkt, sizeof(Packet), 0,
                            (sockaddr*)&from_addr, &from_len);
    
    if (recv_len > 0 && verifyChecksum(&recv_pkt)) {
        if (recv_pkt.header.flags & FLAG_ACK) {
            std::cout << "[挥手] 收到最终ACK，连接正常关闭" << std::endl;
        } else if (recv_pkt.header.flags & FLAG_FIN) {
            // 可能是重传的FIN，重新发送FIN-ACK
            std::cout << "[挥手] 收到重复FIN，重发FIN-ACK" << std::endl;
            sendto(g_socket, (char*)&fin_ack_pkt, HEADER_SIZE, 0,
                   (sockaddr*)&g_sender_addr, g_sender_addr_len);
        }
    } else {
        std::cout << "[挥手] 等待最终ACK超时，假定连接已关闭" << std::endl;
    }
    
    return true;
}
