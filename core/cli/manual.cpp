#include "sr/Utf8Args.h"
#include "sr/manual/Session.h"
#include <iostream>
#include <filesystem>

int main(int argc,char** argv) {
    std::string dir=argc>1?utf8Args(argc,argv)[1]:"core/data/manual";
    std::filesystem::create_directories(std::filesystem::u8path(dir));
    sr::manual::Session session(dir);
    std::string line;
    while (std::getline(std::cin,line)) {
        const auto reply=session.handle(line);
        std::cout<<reply<<std::endl;
    }
}
