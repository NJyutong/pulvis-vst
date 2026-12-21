#include "licensing/license.hpp"
#include <iostream>
#include <iterator>
int main(int argc,char** argv){
    using namespace pulvis::licensing;
    if(argc==3&&std::string(argv[1])=="identity"){
        Manager m(argv[2],"");
        m.load();
        auto code=m.activationCode();
        if(code.size()!=98||m.current.status!=Status::Personal)return 9;
        std::cout<<code;
        return 0;
    }
    if(argc==4&&std::string(argv[1])=="bind"){
        std::cout<<bindComputer(argv[2],argv[3]);
        return 0;
    }
    if(argc==4&&std::string(argv[3]).find(".pulvislicense")!=std::string::npos){
        Manager m(argv[2],argv[1]);
        m.load();
        if(m.current.status!=Status::Personal)return 3;
        auto binding=m.binding;
        m.declareEmerging();
        if(m.current.status!=Status::Emerging||binding!=m.binding)return 4;
        m.importFile(argv[3]);
        if(m.current.status!=Status::Valid)return 5;
        auto saved=m.current.id;
        m.importFile(std::filesystem::path(argv[3]).parent_path()/"broken.pulvislicense");
        if(m.message!=Status::Damaged||m.current.id!=saved)return 6;
        m.load();
        if(m.current.id!=saved||m.current.status!=Status::Valid)return 7;
        m.remove();
        return m.current.status==Status::Personal&&binding==m.binding?0:8;
    }
    if(argc!=4)return 2;
    std::string file(std::istreambuf_iterator<char>(std::cin),{});
    auto cert=verify(file,argv[1],std::stoll(argv[2]),argv[3]);
    std::cout<<int(cert.status)<<" "<<cert.type<<" "<<cert.id<<" "<<cert.expires<<"\n";
    return 0;
}
