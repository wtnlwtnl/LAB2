/**
 * testfile_generator.cpp - 测试文件生成器
 * 用于生成不同大小的测试文件
 */

#include <iostream>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <string>
#include <sstream>
#include <iomanip>
#include <windows.h>

// 生成随机可打印字符
char randomChar() {
    const char charset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    return charset[rand() % (sizeof(charset) - 1)];
}

// 格式化文件大小
std::string formatSize(long long bytes) {
    std::stringstream ss;
    if (bytes < 1024) {
        ss << bytes << " B";
    } else if (bytes < 1024 * 1024) {
        ss << std::fixed << std::setprecision(2) << (bytes / 1024.0) << " KB";
    } else {
        ss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0)) << " MB";
    }
    return ss.str();
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(65001);
    std::cout << "========================================" << std::endl;
    std::cout << "          测试文件生成器" << std::endl;
    std::cout << "========================================" << std::endl;
    
    std::string filename = "testfile.txt";
    long long size_kb = 100;  // 默认100KB
    
    // 解析命令行参数
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            filename = argv[++i];
        } else if (arg == "-s" && i + 1 < argc) {
            size_kb = atoll(argv[++i]);
            if (size_kb <= 0) size_kb = 100;
        } else if (arg == "-h" || arg == "--help") {
            std::cout << "用法: testfile_generator.exe [选项]" << std::endl;
            std::cout << "选项:" << std::endl;
            std::cout << "  -o <文件名>   输出文件名 (默认: testfile.txt)" << std::endl;
            std::cout << "  -s <大小KB>   文件大小(KB) (默认: 100)" << std::endl;
            std::cout << "  -h, --help    显示帮助信息" << std::endl;
            std::cout << std::endl;
            std::cout << "示例:" << std::endl;
            std::cout << "  testfile_generator.exe -o test.txt -s 1024  生成1MB文件" << std::endl;
            std::cout << "  testfile_generator.exe -s 10240            生成10MB文件" << std::endl;
            return 0;
        }
    }
    
    long long size_bytes = size_kb * 1024;
    
    std::cout << std::endl;
    std::cout << "[信息] 输出文件: " << filename << std::endl;
    std::cout << "[信息] 目标大小: " << formatSize(size_bytes) << std::endl;
    std::cout << std::endl;
    
    // 初始化随机数种子
    srand((unsigned int)time(NULL));
    
    // 创建文件
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "[错误] 无法创建文件: " << filename << std::endl;
        return -1;
    }
    
    std::cout << "[进度] 正在生成文件..." << std::endl;
    
    // 使用缓冲区写入，提高效率
    const int BUFFER_SIZE = 4096;
    char buffer[BUFFER_SIZE];
    long long written = 0;
    int last_percent = -1;
    
    while (written < size_bytes) {
        int chunk_size = (int)std::min((long long)BUFFER_SIZE, size_bytes - written);
        
        // 填充缓冲区
        for (int i = 0; i < chunk_size; i++) {
            // 每80个字符换一行，更易于阅读
            if ((written + i) % 80 == 79) {
                buffer[i] = '\n';
            } else {
                buffer[i] = randomChar();
            }
        }
        
        file.write(buffer, chunk_size);
        written += chunk_size;
        
        // 显示进度
        int percent = (int)((written * 100) / size_bytes);
        if (percent != last_percent && percent % 10 == 0) {
            std::cout << "[进度] " << percent << "% (" << formatSize(written) << ")" << std::endl;
            last_percent = percent;
        }
    }
    
    file.close();
    
    std::cout << std::endl;
    std::cout << "[成功] 文件生成完成!" << std::endl;
    std::cout << "[信息] 文件名: " << filename << std::endl;
    std::cout << "[信息] 文件大小: " << formatSize(written) << std::endl;
    
    std::cout << std::endl << "按任意键退出..." << std::endl;
    getchar();
    
    return 0;
}
