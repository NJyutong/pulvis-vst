#include "licensing/sync.hpp"
#include "trusted.hpp"
#include <iostream>
#include <fstream>
#include <iterator>
int main(int argc,char** argv){
    using namespace pulvis::licensing;
    if(argc==3&&std::string(argv[1])=="activate"){
        Manager m(argv[2],std::string(trustedKeys));
        std::string code;std::getline(std::cin,code);
        auto result=activate(m,code);
        if(result!=Status::Valid)return 50+int(result);
        Manager restart(argv[2],std::string(trustedKeys));restart.load();
        return restart.current.status==Status::Valid&&restart.current.id==m.current.id?0:49;
    }
    if(argc==4&&std::string(argv[1])=="remote"){
        auto data=fetchStatus(argv[2]);
        Decision d;
        if(checkDecision(data,trustedKeys,d)!=Status::Valid||d.id!=argv[2]||
           (d.revoked?"revoke":"restore")!=std::string(argv[3]))return 33;
        std::cout<<"PASS HTTPS signed status "<<d.revision;
        return 0;
    }
    if(argc==5&&std::string(argv[1])=="updates"){
        Manager m(argv[3],argv[2]);
        auto dir=std::filesystem::path(argv[3]).parent_path();
        m.importFile(argv[4]);
        if(m.current.status!=Status::Valid)return 20;
        auto response=[&](const char* name){
            std::ifstream in(dir/name,std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in),{});
        };
        m.applyUpdate(response("other.pulvisstatus"),true);
        if(m.message!=Status::Scope||m.current.status!=Status::Valid)return 30;
        m.importFile(dir/"other.pulvisstatus");
        if(m.current.status!=Status::Valid)return 21;
        m.importFile(dir/"bad.pulvisstatus");
        if(m.message!=Status::BadSignature)return 22;
        m.applyUpdate(response("stop.pulvisstatus"),true);
        if(m.current.status!=Status::Revoked)return 23;
        Manager restart(argv[3],argv[2]);
        restart.load();
        if(restart.current.status!=Status::Revoked)return 24;
        restart.applyUpdate("",true);
        if(restart.current.status!=Status::Revoked)return 31;
        restart.remove();restart.importFile(argv[4]);
        if(restart.message!=Status::Revoked)return 25;
        if(restart.current.status!=Status::Revoked)return 34;
        restart.applyUpdate(response("again.pulvisstatus"),true);
        if(restart.current.status!=Status::Valid)return 32;
        restart.applyUpdate(response("again.pulvisstatus"),true);
        if(restart.current.status!=Status::Valid)return 26;
        restart.importFile(dir/"stop.pulvisstatus");
        if(restart.message!=Status::Stale)return 27;
        m.load();
        if(m.current.status!=Status::Valid)return 28;
        m.remove();
        std::cout<<"PASS updates";
        return 0;
    }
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
