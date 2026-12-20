#include "sr/manual/Session.h"
#include <iostream>
#include <filesystem>

int main(int argc,char** argv) {
    std::string dir=argc>1?argv[1]:"core/data/manual";
    std::filesystem::create_directories(dir);
    sr::manual::Session session(dir);
    std::string line;
    while (std::getline(std::cin,line)) {
        const auto reply=session.handle(line);
        std::cout<<reply<<std::endl;
    }
}
