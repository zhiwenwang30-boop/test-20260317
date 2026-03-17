#include <iostream>
int main(int argc, char** argv) {
    float dist = (argc > 1) ? std::stof(argv[1]) : 2.0;
    std::cout << "--- 智驾感知系统 ---" << std::endl;
    if (dist < 1.0) std::cout << "报警: 紧急刹车!" << std::endl;
    else std::cout << "状态: 安全行驶" << std::endl;
    return 0;
}