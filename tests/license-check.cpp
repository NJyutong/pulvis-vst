#include "licensing/license.hpp"
#include <iostream>
#include <iterator>
int main(int argc,char** argv){
    using namespace pulvis::licensing;
    if(argc==4){
        Manager m(argv[2],argv[1]);
        m.load();
        if(m.current.status!=Status::Personal)return 3;
        m.declareEmerging();
        if(m.current.status!=Status::Emerging)return 4;
        m.importFile(argv[3]);
        if(m.current.status!=Status::Valid)return 5;
        auto saved=m.current.id;
        m.importFile(std::filesystem::path(argv[3]).parent_path()/"broken.pulvislicense");
        if(m.message!=Status::Damaged||m.current.id!=saved)return 6;
        m.load();
        if(m.current.id!=saved||m.current.status!=Status::Valid)return 7;
        m.remove();
        return m.current.status==Status::Personal?0:8;
    }
    if(argc!=3)return 2;
    std::string file(std::istreambuf_iterator<char>(std::cin),{});
    auto cert=verify(file,argv[1],std::stoll(argv[2]));
    std::cout<<int(cert.status)<<" "<<cert.type<<" "<<cert.id<<" "<<cert.expires<<"\n";
    return 0;
}
