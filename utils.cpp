/**
 * utils.cpp - 工具函数实现
 * 包含校验和计算、网络初始化等公共函数的实现
 */

#include "utils.h"
#include <sstream>
#include <iomanip>
#include <cstdlib>

// 全局丢包率变量
int LOSS_RATE = 0;

// ==================== Winsock初始化与清理 ====================

bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "[错误] WSAStartup失败，错误码: " << result << std::endl;
        return false;
    }
    std::cout << "[信息] Winsock初始化成功" << std::endl;
    return true;
}

void cleanupWinsock() {
    WSACleanup();
    std::cout << "[信息] Winsock已清理" << std::endl;
}

// ==================== 套接字操作 ====================

SOCKET createUDPSocket() {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "[错误] 创建套接字失败，错误码: " << WSAGetLastError() << std::endl;
        return INVALID_SOCKET;
    }
    return sock;
}

bool bindSocket(SOCKET sock, int port) {
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    
    if (bind(sock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[错误] 绑定端口 " << port << " 失败，错误码: " 
                  << WSAGetLastError() << std::endl;
        return false;
    }
    std::cout << "[信息] 成功绑定到端口 " << port << std::endl;
    return true;
}

bool setNonBlocking(SOCKET sock) {
    u_long mode = 1;
    if (ioctlsocket(sock, FIONBIO, &mode) != 0) {
        std::cerr << "[错误] 设置非阻塞模式失败" << std::endl;
        return false;
    }
    return true;
}

bool setRecvTimeout(SOCKET sock, int timeout_ms) {
    DWORD timeout = timeout_ms;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) < 0) {
        std::cerr << "[错误] 设置接收超时失败" << std::endl;
        return false;
    }
    return true;
}

// ==================== 校验和计算 ====================

uint16_t calculateChecksum(const void* data, int len) {
    const uint16_t* ptr = (const uint16_t*)data;
    uint32_t sum = 0;
    
    // 按16位累加
    while (len > 1) {
        sum += *ptr++;
        len -= 2;
    }
    
    // 处理奇数长度
    if (len == 1) {
        sum += *(const uint8_t*)ptr;
    }
    
    // 将32位结果折叠为16位
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    
    // 取反
    return (uint16_t)(~sum);
}

uint16_t calculatePacketChecksum(const Packet* pkt) {
    // 创建临时副本，将校验和字段置零后计算
    Packet temp = *pkt;
    temp.header.checksum = 0;
    
    // 只计算头部和有效数据部分
    int total_len = HEADER_SIZE + pkt->header.data_len;
    return calculateChecksum(&temp, total_len);
}

bool verifyChecksum(const Packet* pkt) {
    uint16_t received_checksum = pkt->header.checksum;
    uint16_t calculated_checksum = calculatePacketChecksum(pkt);
    
    // 注意：由于我们取反了，正确的校验和应该相同
    // 或者可以用另一种验证方式
    Packet temp = *pkt;
    temp.header.checksum = 0;
    int total_len = HEADER_SIZE + pkt->header.data_len;
    
    const uint16_t* ptr = (const uint16_t*)&temp;
    uint32_t sum = 0;
    int len = total_len;
    
    while (len > 1) {
        sum += *ptr++;
        len -= 2;
    }
    if (len == 1) {
        sum += *(const uint8_t*)ptr;
    }
    
    // 加上收到的校验和
    sum += received_checksum;
    
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    
    // 如果结果为0xFFFF，则校验正确
    return (sum == 0xFFFF);
}

void setChecksum(Packet* pkt) {
    pkt->header.checksum = 0;
    pkt->header.checksum = calculatePacketChecksum(pkt);
}

// ==================== 数据包创建函数 ====================

void createSynPacket(Packet* pkt, uint32_t seq_num, uint16_t window_size) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.seq_num = seq_num;
    pkt->header.flags = FLAG_SYN;
    pkt->header.window_size = window_size;
    pkt->header.data_len = 0;
    setChecksum(pkt);
}

void createSynAckPacket(Packet* pkt, uint32_t seq_num, uint32_t ack_num, uint16_t window_size) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.seq_num = seq_num;
    pkt->header.ack_num = ack_num;
    pkt->header.flags = FLAG_SYN | FLAG_ACK;
    pkt->header.window_size = window_size;
    pkt->header.data_len = 0;
    setChecksum(pkt);
}

void createAckPacket(Packet* pkt, uint32_t ack_num, uint16_t window_size, uint32_t sack_bits) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.ack_num = ack_num;
    pkt->header.flags = FLAG_ACK;
    if (sack_bits != 0) {
        pkt->header.flags |= FLAG_SACK;
        pkt->header.sack_bits = sack_bits;
    }
    pkt->header.window_size = window_size;
    pkt->header.data_len = 0;
    setChecksum(pkt);
}

void createDataPacket(Packet* pkt, uint32_t seq_num, const char* data, uint16_t data_len, uint16_t window_size) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.seq_num = seq_num;
    pkt->header.flags = FLAG_DATA;
    pkt->header.window_size = window_size;
    pkt->header.data_len = data_len;
    if (data_len > 0 && data != nullptr) {
        memcpy(pkt->data, data, data_len);
    }
    setChecksum(pkt);
}

void createFinPacket(Packet* pkt, uint32_t seq_num) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.seq_num = seq_num;
    pkt->header.flags = FLAG_FIN;
    pkt->header.data_len = 0;
    setChecksum(pkt);
}

void createFinAckPacket(Packet* pkt, uint32_t seq_num, uint32_t ack_num) {
    memset(pkt, 0, sizeof(Packet));
    pkt->header.seq_num = seq_num;
    pkt->header.ack_num = ack_num;
    pkt->header.flags = FLAG_FIN | FLAG_ACK;
    pkt->header.data_len = 0;
    setChecksum(pkt);
}

// ==================== 调试和辅助函数 ====================

void printPacketInfo(const Packet* pkt, const char* prefix) {
    std::cout << prefix << " | ";
    std::cout << "Seq:" << pkt->header.seq_num << " ";
    std::cout << "Ack:" << pkt->header.ack_num << " ";
    std::cout << "Flags:";
    if (pkt->header.flags & FLAG_SYN) std::cout << "SYN ";
    if (pkt->header.flags & FLAG_ACK) std::cout << "ACK ";
    if (pkt->header.flags & FLAG_FIN) std::cout << "FIN ";
    if (pkt->header.flags & FLAG_DATA) std::cout << "DATA ";
    if (pkt->header.flags & FLAG_SACK) std::cout << "SACK ";
    std::cout << "| Win:" << pkt->header.window_size;
    std::cout << " Len:" << pkt->header.data_len;
    if (pkt->header.flags & FLAG_SACK) {
        std::cout << " SACK_bits:0x" << std::hex << pkt->header.sack_bits << std::dec;
    }
    std::cout << std::endl;
}

bool simulateLoss() {
    if (LOSS_RATE <= 0) return false;
    if (LOSS_RATE >= 100) return true;
    return (rand() % 100) < LOSS_RATE;
}

std::string getCurrentTimeString() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

long long getElapsedMs(std::chrono::steady_clock::time_point start) {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
}

std::string formatBytes(long long bytes) {
    std::stringstream ss;
    if (bytes < 1024) {
        ss << bytes << " B";
    } else if (bytes < 1024 * 1024) {
        ss << std::fixed << std::setprecision(2) << (bytes / 1024.0) << " KB";
    } else if (bytes < 1024 * 1024 * 1024) {
        ss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0)) << " MB";
    } else {
        ss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0 * 1024.0)) << " GB";
    }
    return ss.str();
}

std::string formatSpeed(double bytes_per_sec) {
    std::stringstream ss;
    if (bytes_per_sec < 1024) {
        ss << std::fixed << std::setprecision(2) << bytes_per_sec << " B/s";
    } else if (bytes_per_sec < 1024 * 1024) {
        ss << std::fixed << std::setprecision(2) << (bytes_per_sec / 1024.0) << " KB/s";
    } else {
        ss << std::fixed << std::setprecision(2) << (bytes_per_sec / (1024.0 * 1024.0)) << " MB/s";
    }
    return ss.str();
}
