/**
 * sender.cpp - 发送端实现
 * 功能：建立连接、发送文件、流水线传输、RENO拥塞控制、关闭连接
 */

#include "utils.h"
#include <map>
#include <set>
#include <ws2tcpip.h> 

// ==================== 全局变量 ====================

SOCKET g_socket = INVALID_SOCKET;
sockaddr_in g_receiver_addr;
int g_receiver_addr_len = sizeof(g_receiver_addr);

// 发送端状态
uint32_t g_next_seq_num = 0;           // 下一个要发送的序列号
uint32_t g_base = 0;                   // 发送窗口基序号
int g_window_size = DEFAULT_WINDOW_SIZE;  // 窗口大小
int g_recv_window = DEFAULT_WINDOW_SIZE;  // 接收端窗口大小

// 发送缓冲区
std::map<uint32_t, SendPacketInfo> g_send_buffer;

// 拥塞控制器
CongestionController g_congestion;

// 统计信息
long long g_total_bytes_sent = 0;
long long g_total_packets_sent = 0;
long long g_total_retransmissions = 0;

// ==================== 函数声明 ====================

bool establishConnection(const char* receiver_ip);
bool sendFile(const char* filename);
bool closeConnection();
void handleAck(const Packet& ack_pkt);
bool sendPacket(Packet& pkt);
bool waitForAck(int timeout_ms);
void retransmitPacket(uint32_t seq_num);
void checkTimeouts();

// ==================== 主函数 ====================

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(65001);
    std::cout << "========================================" << std::endl;
    std::cout << "      可靠数据传输协议 - 发送端" << std::endl;
    std::cout << "========================================" << std::endl;
    
    // 解析命令行参数
    std::string receiver_ip = "127.0.0.1";
    std::string filename = "testfile.txt";
    int window_size = DEFAULT_WINDOW_SIZE;
    int loss_rate = 0;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-ip" && i + 1 < argc) {
            receiver_ip = argv[++i];
        } else if (arg == "-f" && i + 1 < argc) {
            filename = argv[++i];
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
            std::cout << "用法: sender.exe [选项]" << std::endl;
            std::cout << "选项:" << std::endl;
            std::cout << "  -ip <IP地址>    接收端IP地址 (默认: 127.0.0.1)" << std::endl;
            std::cout << "  -f <文件名>     要发送的文件 (默认: testfile.txt)" << std::endl;
            std::cout << "  -w <窗口大小>   发送窗口大小 (默认: 16)" << std::endl;
            std::cout << "  -loss <丢包率>  模拟丢包率(0-100) (默认: 0)" << std::endl;
            std::cout << "  -h, --help      显示帮助信息" << std::endl;
            return 0;
        }
    }
    
    g_window_size = window_size;
    LOSS_RATE = loss_rate;
    
    std::cout << std::endl;
    std::cout << "[配置信息]" << std::endl;
    std::cout << "  接收端地址: " << receiver_ip << ":" << RECEIVER_PORT << std::endl;
    std::cout << "  发送文件: " << filename << std::endl;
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
    if (!bindSocket(g_socket, SENDER_PORT)) {
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    
    // 设置接收超时
    setRecvTimeout(g_socket, TIMEOUT_MS);
    
    // 设置接收端地址
    memset(&g_receiver_addr, 0, sizeof(g_receiver_addr));
    g_receiver_addr.sin_family = AF_INET;
    g_receiver_addr.sin_port = htons(ROUTER_PORT); // 发送给 Router
    //g_receiver_addr.sin_port = htons(RECEIVER_PORT); // 直连 Receiver
    g_receiver_addr.sin_addr.s_addr = inet_addr(receiver_ip.c_str());
    
    // 建立连接
    std::cout << "[阶段1] 正在建立连接..." << std::endl;
    if (!establishConnection(receiver_ip.c_str())) {
        std::cerr << "[错误] 建立连接失败" << std::endl;
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    std::cout << "[阶段1] 连接建立成功!" << std::endl << std::endl;
    
    // 发送文件
    std::cout << "[阶段2] 开始传输文件..." << std::endl;
    auto start_time = std::chrono::steady_clock::now();
    
    if (!sendFile(filename.c_str())) {
        std::cerr << "[错误] 文件传输失败" << std::endl;
        closesocket(g_socket);
        cleanupWinsock();
        return -1;
    }
    
    auto end_time = std::chrono::steady_clock::now();
    long long duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_time - start_time).count();
    
    std::cout << "[阶段2] 文件传输完成!" << std::endl << std::endl;
    
    // 关闭连接
    std::cout << "[阶段3] 正在关闭连接..." << std::endl;
    if (!closeConnection()) {
        std::cerr << "[警告] 关闭连接异常" << std::endl;
    }
    std::cout << "[阶段3] 连接已关闭!" << std::endl << std::endl;
    
    // 显示统计信息
    std::cout << "========================================" << std::endl;
    std::cout << "           传输统计信息" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  传输数据量: " << formatBytes(g_total_bytes_sent) << std::endl;
    std::cout << "  发送数据包: " << g_total_packets_sent << " 个" << std::endl;
    std::cout << "  重传次数: " << g_total_retransmissions << " 次" << std::endl;
    std::cout << "  传输时间: " << duration_ms / 1000.0 << " 秒" << std::endl;
    if (duration_ms > 0) {
        double throughput = (g_total_bytes_sent * 1000.0) / duration_ms;
        std::cout << "  平均吞吐率: " << formatSpeed(throughput) << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    // 清理
    closesocket(g_socket);
    cleanupWinsock();
    
    std::cout << std::endl << "按任意键退出..." << std::endl;
    getchar();
    
    return 0;
}

// ==================== 建立连接 (三次握手) ====================

bool establishConnection(const char* receiver_ip) {
    Packet syn_pkt, recv_pkt;
    int retries = 0;
    
    // 初始化序列号
    g_next_seq_num = rand() % 10000;
    g_base = g_next_seq_num;
    
    while (retries < MAX_RETRIES) {
        // 发送SYN
        createSynPacket(&syn_pkt, g_next_seq_num, g_window_size);
        
        std::cout << "[握手] 发送SYN, seq=" << g_next_seq_num << std::endl;
        
        if (sendto(g_socket, (char*)&syn_pkt, HEADER_SIZE, 0,
                   (sockaddr*)&g_receiver_addr, g_receiver_addr_len) == SOCKET_ERROR) {
            std::cerr << "[错误] 发送SYN失败" << std::endl;
            retries++;
            continue;
        }
        
        // 等待SYN-ACK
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
            
            // 检查是否是SYN-ACK
            if ((recv_pkt.header.flags & (FLAG_SYN | FLAG_ACK)) == (FLAG_SYN | FLAG_ACK)) {
                if (recv_pkt.header.ack_num == g_next_seq_num + 1) {
                    std::cout << "[握手] 收到SYN-ACK, ack=" << recv_pkt.header.ack_num 
                              << ", 对方窗口=" << recv_pkt.header.window_size << std::endl;
                    
                    // 更新接收端窗口大小
                    g_recv_window = recv_pkt.header.window_size;
                    
                    // 发送ACK完成握手
                    g_next_seq_num++;
                    g_base = g_next_seq_num;
                    
                    Packet ack_pkt;
                    createAckPacket(&ack_pkt, recv_pkt.header.seq_num + 1, g_window_size);
                    
                    sendto(g_socket, (char*)&ack_pkt, HEADER_SIZE, 0,
                           (sockaddr*)&g_receiver_addr, g_receiver_addr_len);
                    
                    std::cout << "[握手] 发送ACK, ack=" << recv_pkt.header.seq_num + 1 << std::endl;
                    
                    return true;
                }
            }
        } else {
            std::cout << "[握手] 超时，重试 " << (retries + 1) << "/" << MAX_RETRIES << std::endl;
        }
        
        retries++;
    }
    
    return false;
}

// ==================== 发送数据包 ====================

bool sendPacket(Packet& pkt) {
    // 模拟丢包
    if (simulateLoss()) {
        std::cout << "[模拟] 丢弃发送数据包, seq=" << pkt.header.seq_num << std::endl;
        return true;  // 假装发送成功
    }
    
    int sent = sendto(g_socket, (char*)&pkt, HEADER_SIZE + pkt.header.data_len, 0,
                      (sockaddr*)&g_receiver_addr, g_receiver_addr_len);
    
    if (sent == SOCKET_ERROR) {
        std::cerr << "[错误] 发送数据包失败, seq=" << pkt.header.seq_num << std::endl;
        return false;
    }
    
    return true;
}

// ==================== 发送文件 ====================

bool sendFile(const char* filename) {
    // 打开文件
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "[错误] 无法打开文件: " << filename << std::endl;
        return false;
    }
    
    // 获取文件大小
    file.seekg(0, std::ios::end);
    long long file_size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::cout << "[信息] 文件大小: " << formatBytes(file_size) << std::endl;
    
    // 读取文件数据
    std::vector<char> file_data(file_size);
    file.read(file_data.data(), file_size);
    file.close();
    
    // 计算总数据包数
    int total_packets = (file_size + MAX_DATA_SIZE - 1) / MAX_DATA_SIZE;
    std::cout << "[信息] 需要发送 " << total_packets << " 个数据包" << std::endl;
    
    // 初始化发送状态
    g_send_buffer.clear();
    long long bytes_sent = 0;
    int packets_created = 0;
    
    // 发送循环
    while (g_base < g_next_seq_num || bytes_sent < file_size) {
        // 计算有效窗口大小
        int effective_window = g_congestion.getEffectiveWindow(g_recv_window);
        
        // 发送窗口内的数据包
        while (g_next_seq_num < g_base + effective_window && bytes_sent < file_size) {
            // 创建数据包
            long long offset = (long long)packets_created * MAX_DATA_SIZE;
            int data_len = (int)std::min((long long)MAX_DATA_SIZE, file_size - offset);
            
            if (data_len <= 0) break;
            
            SendPacketInfo pkt_info;
            createDataPacket(&pkt_info.packet, g_next_seq_num, 
                           file_data.data() + offset, data_len, g_window_size);
            pkt_info.send_time = std::chrono::steady_clock::now();
            pkt_info.acked = false;
            pkt_info.retries = 0;
            
            // 发送数据包
            if (!sendPacket(pkt_info.packet)) {
                std::cerr << "[错误] 发送失败" << std::endl;
                return false;
            }
            
            std::cout << "[发送] seq=" << g_next_seq_num 
                      << ", len=" << data_len 
                      << ", cwnd=" << (int)g_congestion.cwnd
                      << ", state=" << g_congestion.getStateString() << std::endl;
            
            // 保存到发送缓冲区
            g_send_buffer[g_next_seq_num] = pkt_info;
            
            g_next_seq_num++;
            packets_created++;
            bytes_sent += data_len;
            g_total_packets_sent++;
        }
        
        // 接收ACK
        Packet ack_pkt;
        sockaddr_in from_addr;
        int from_len = sizeof(from_addr);
        
        int recv_len = recvfrom(g_socket, (char*)&ack_pkt, sizeof(Packet), 0,
                                (sockaddr*)&from_addr, &from_len);
        
        if (recv_len > 0) {
            // 验证校验和
            if (!verifyChecksum(&ack_pkt)) {
                std::cout << "[警告] 收到损坏的ACK，忽略" << std::endl;
                continue;
            }
            
            // 模拟ACK丢失
            if (simulateLoss()) {
                std::cout << "[模拟] 丢弃收到的ACK, ack=" << ack_pkt.header.ack_num << std::endl;
                continue;
            }
            
            // 处理ACK
            if (ack_pkt.header.flags & FLAG_ACK) {
                handleAck(ack_pkt);
            }
        } else {
            // 超时，检查是否需要重传
            checkTimeouts();
        }
        
        // 显示进度
        static int last_progress = -1;
        int progress = (g_base * 100) / (packets_created > 0 ? packets_created : 1);
        if (progress != last_progress && progress <= 100) {
            std::cout << "[进度] " << progress << "% 完成" << std::endl;
            last_progress = progress;
        }
        
        // 检查是否所有数据包都已确认
        if (g_send_buffer.empty() && bytes_sent >= file_size) {
            break;
        }
    }
    
    g_total_bytes_sent = bytes_sent;
    return true;
}

// ==================== 处理ACK ====================

void handleAck(const Packet& ack_pkt) {
    uint32_t ack_num = ack_pkt.header.ack_num;
    g_recv_window = ack_pkt.header.window_size;
    
    std::cout << "[收到] ACK=" << ack_num;
    
    // 处理SACK
    if (ack_pkt.header.flags & FLAG_SACK) {
        std::cout << ", SACK_bits=0x" << std::hex << ack_pkt.header.sack_bits << std::dec;
        
        // 根据SACK位图标记已确认的数据包
        uint32_t sack_bits = ack_pkt.header.sack_bits;
        for (int i = 0; i < 32 && sack_bits != 0; i++) {
            if (sack_bits & (1 << i)) {
                uint32_t sacked_seq = ack_num + i;
                auto it = g_send_buffer.find(sacked_seq);
                if (it != g_send_buffer.end()) {
                    it->second.acked = true;
                }
            }
        }
    }
    std::cout << std::endl;
    
    // 检查是否是重复ACK
    if (ack_num == g_base) {
        // 重复ACK
        if (g_congestion.onDupAck()) {
            // 触发快速重传
            std::cout << "[快速重传] 重传seq=" << g_base << std::endl;
            retransmitPacket(g_base);
        }
    } else if (ack_num > g_base) {
        // 新ACK，移动窗口
        // 移除已确认的数据包
        while (g_base < ack_num) {
            g_send_buffer.erase(g_base);
            g_base++;
        }
        
        g_congestion.onNewAck();
    }
}

// ==================== 重传数据包 ====================

void retransmitPacket(uint32_t seq_num) {
    auto it = g_send_buffer.find(seq_num);
    if (it != g_send_buffer.end() && !it->second.acked) {
        it->second.retries++;
        it->second.send_time = std::chrono::steady_clock::now();
        
        sendPacket(it->second.packet);
        g_total_retransmissions++;
        
        std::cout << "[重传] seq=" << seq_num 
                  << ", 第" << it->second.retries << "次重传" << std::endl;
    }
}

// ==================== 检查超时 ====================

void checkTimeouts() {
    auto now = std::chrono::steady_clock::now();
    
    for (auto& pair : g_send_buffer) {
        if (!pair.second.acked) {
            long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - pair.second.send_time).count();
            
            if (elapsed > TIMEOUT_MS) {
                if (pair.second.retries >= MAX_RETRIES) {
                    std::cerr << "[错误] 数据包 seq=" << pair.first 
                              << " 重传次数超过上限" << std::endl;
                    continue;
                }
                
                // 超时重传
                g_congestion.onTimeout();
                retransmitPacket(pair.first);
            }
        }
    }
}

// ==================== 关闭连接 (四次挥手) ====================

bool closeConnection() {
    Packet fin_pkt, recv_pkt;
    int retries = 0;
    
    while (retries < MAX_RETRIES) {
        // 发送FIN
        createFinPacket(&fin_pkt, g_next_seq_num);
        
        std::cout << "[挥手] 发送FIN, seq=" << g_next_seq_num << std::endl;
        
        if (sendto(g_socket, (char*)&fin_pkt, HEADER_SIZE, 0,
                   (sockaddr*)&g_receiver_addr, g_receiver_addr_len) == SOCKET_ERROR) {
            std::cerr << "[错误] 发送FIN失败" << std::endl;
            retries++;
            continue;
        }
        
        // 等待FIN-ACK
        sockaddr_in from_addr;
        int from_len = sizeof(from_addr);
        int recv_len = recvfrom(g_socket, (char*)&recv_pkt, sizeof(Packet), 0,
                                (sockaddr*)&from_addr, &from_len);
        
        if (recv_len > 0) {
            if (!verifyChecksum(&recv_pkt)) {
                std::cout << "[挥手] 收到损坏的数据包，忽略" << std::endl;
                continue;
            }
            
            if ((recv_pkt.header.flags & (FLAG_FIN | FLAG_ACK)) == (FLAG_FIN | FLAG_ACK)) {
                std::cout << "[挥手] 收到FIN-ACK" << std::endl;
                
                // 发送最终ACK
                Packet ack_pkt;
                createAckPacket(&ack_pkt, recv_pkt.header.seq_num + 1, g_window_size);
                
                sendto(g_socket, (char*)&ack_pkt, HEADER_SIZE, 0,
                       (sockaddr*)&g_receiver_addr, g_receiver_addr_len);
                
                std::cout << "[挥手] 发送最终ACK" << std::endl;
                
                return true;
            }
        } else {
            std::cout << "[挥手] 超时，重试 " << (retries + 1) << "/" << MAX_RETRIES << std::endl;
        }
        
        retries++;
    }
    
    return false;
}
