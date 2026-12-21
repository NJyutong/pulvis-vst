#include "license.hpp"
#include "trusted.hpp"
#include <fstream>
#include <ctime>
#include <cstdlib>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#endif
namespace pulvis::licensing {
namespace fs=std::filesystem;
namespace {
fs::path location(){
#ifdef _WIN32
    wchar_t folder[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder)))throw std::runtime_error("profile");
    auto root=fs::path(folder);
#else
    auto home=std::getenv("HOME");
    if(!home||*home!='/')throw std::runtime_error("profile");
    auto root=fs::path(home)/"Library/Application Support";
#endif
    return root/"Pulvis"/"active.pulvislicense";
}
std::string read(const fs::path& path){
    if(!fs::is_regular_file(path)||fs::file_size(path)>4096)return {};
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("open");
    std::string bytes(4097,0);
    in.read(bytes.data(),bytes.size());
    if(in.bad())throw std::runtime_error("read");
    bytes.resize(in.gcount());
    return bytes;
}
void save(const fs::path& dest,const std::string& data){
    fs::create_directories(dest.parent_path());
    auto tmp=dest;tmp+=".tmp";
    if(fs::is_symlink(tmp))throw std::runtime_error("link");
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out.write(data.data(),data.size());
    out.close();
    if(!out)throw std::runtime_error("write");
#ifdef _WIN32
    if(!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("replace");
#else
    fs::rename(tmp,dest);
#endif
}
}
fs::path Manager::file()const{return testFile.empty()?location():testFile;}
std::string_view Manager::keys()const{return testFile.empty()?std::string_view(trustedKeys):std::string_view(keyring);}
void Manager::load(){
    current={};message=Status::Personal;
    try{
        auto path=file();
        if(!fs::exists(path))return;
        auto bytes=read(path);
        if(bytes=="emerging\n")current.status=Status::Emerging;
        else current=verify(bytes,keys(),std::time(nullptr));
    }catch(...){current.status=Status::Storage;}
}
void Manager::importFile(const fs::path& path){
    if(path.empty())return;
    try{
        if(path.extension()!=".pulvislicense"){message=Status::Damaged;return;}
        auto data=read(path);
        auto parsed=verify(data,keys(),std::time(nullptr));
        if(parsed.status!=Status::Valid){message=parsed.status;return;}
        save(file(),data);current=parsed;message=Status::Valid;
    }catch(...){message=Status::Storage;}
}
void Manager::declareEmerging(){
    if(current.status==Status::Valid)return;
    try{save(file(),"emerging\n");load();}catch(...){message=Status::Storage;}
}
void Manager::remove(){
    try{fs::remove(file());load();}catch(...){message=Status::Storage;}
}
#ifdef _WIN32
fs::path pickCertificate(int language){
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=GetActiveWindow();
    dialog.lpstrFilter=L"Pulvis\0*.pulvislicense\0\0";
    dialog.lpstrTitle=language==1?L"导入授权证书":language==2?L"Импорт лицензии":L"Import license";
    dialog.lpstrFile=file;dialog.nMaxFile=32768;
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    return GetOpenFileNameW(&dialog)?fs::path(file):fs::path{};
}
void openTerms(int language){
    HMODULE module{};
    wchar_t file[32768]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&openTerms),&module)||!GetModuleFileNameW(module,file,32768))return;
    auto path=fs::path(file).parent_path().parent_path()/"Resources/licenses"/
        (language==1?"LICENSE.zh-CN.txt":language==2?"LICENSE.ru.txt":"Pulvis-PSAL-1.0.txt");
    ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOW);
}
void contact(){ShellExecuteW(nullptr,L"open",wide(contactURL).c_str(),nullptr,nullptr,SW_SHOW);}
#endif
}
