#include "Panel.hpp"
#include <filesystem>
#include <iostream>
int main(int argc,char** argv) {
    namespace fs=std::filesystem;
    if(argc!=3) {std::cerr<<"panel-preview <art directory> <output directory>\n"; return 1;}
    fs::create_directories(argv[2]);
    for(int i=0;i<yota::count;i++) {
        std::string name=std::string(yota::specs[i].art)+".png";
        yota::Panel panel(yota::Style(i),(fs::path(argv[1])/name).c_str());
        if(!panel.save((fs::path(argv[2])/name).c_str())) return 2;
        if(i==0 && !panel.save((fs::path(argv[2])/"shape.png").c_str(),1)) return 3;
        if(i==4 && !panel.save((fs::path(argv[2])/"detail.png").c_str(),2)) return 4;
    }
}
