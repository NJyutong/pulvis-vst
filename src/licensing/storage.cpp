#include "license.hpp"
#include "trusted.hpp"
#include <fstream>
#include <ctime>
#include <cstdlib>
#include <stdexcept>
#include <random>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <unistd.h>
#include <IOKit/IOKitLib.h>
#include <SystemConfiguration/SystemConfiguration.h>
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
std::string computerName(){
#ifdef _WIN32
    wchar_t name[512]{};
    DWORD size=512;
    if(!GetComputerNameExW(ComputerNamePhysicalDnsHostname,name,&size))return {};
    char utf8[2048]{};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name,size,utf8,sizeof(utf8),nullptr,nullptr);
    return std::string(utf8,n);
#else
    auto name=SCDynamicStoreCopyComputerName(nullptr,nullptr);
    char utf8[4096]{};
    if(!name)return gethostname(utf8,sizeof(utf8)-1)==0?utf8:"";
    bool ok=CFStringGetCString(name,utf8,sizeof(utf8),kCFStringEncodingUTF8);
    CFRelease(name);
    return ok?utf8:"";
#endif
}
// Only queried for commercial requests and certificate verification.
std::string deviceIdentity(){
#ifdef _WIN32
    char value[128]{};
    DWORD size=sizeof(value);
    if(RegGetValueA(HKEY_LOCAL_MACHINE,"SOFTWARE\\Microsoft\\Cryptography","MachineGuid",
                    RRF_RT_REG_SZ|RRF_SUBKEY_WOW6464KEY,nullptr,value,&size)!=ERROR_SUCCESS)return {};
    return value;
#else
    auto service=IOServiceGetMatchingService(kIOMainPortDefault,IOServiceMatching("IOPlatformExpertDevice"));
    if(!service)return {};
    auto uuid=IORegistryEntryCreateCFProperty(service,CFSTR("IOPlatformUUID"),kCFAllocatorDefault,0);
    IOObjectRelease(service);
    if(!uuid)return {};
    char value[128]{};
    bool ok=CFGetTypeID(uuid)==CFStringGetTypeID()&&
        CFStringGetCString(static_cast<CFStringRef>(uuid),value,sizeof(value),kCFStringEncodingUTF8);
    CFRelease(uuid);
    return ok?value:"";
#endif
}
std::string randomId(){
    std::random_device random;
    std::uniform_int_distribution<int> nibble(0,15);
    std::string id;
    for(int i=0;i<32;++i)id+="0123456789abcdef"[nibble(random)];
    return id;
}
void save(const fs::path& dest,const std::string& data,bool first=false){
    fs::create_directories(dest.parent_path());
    auto tmp=dest;tmp+="."+randomId()+".tmp";
    struct Cleanup{
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove(path,ec);}
    } cleanup{tmp};
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out.write(data.data(),data.size());
    out.close();
    if(!out)throw std::runtime_error("write");
    if(first){
        // Publish a complete ID once, even when multiple editors open together.
#ifdef _WIN32
        if(!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH)&&!fs::exists(dest))
            throw std::runtime_error("create ID");
#else
        std::error_code ec;
        fs::create_hard_link(tmp,dest,ec);
        if(ec&&!fs::exists(dest))throw std::runtime_error("create ID");
#endif
        return;
    }
#ifdef _WIN32
    if(!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("replace");
#else
    fs::rename(tmp,dest);
#endif
}
}
namespace {
// Immutable, numbered records survive removal or re-import of the original grant.
Status latest(const fs::path& dir,std::string_view keys,const std::string& id,const std::string& key,Decision& result){
    if(!fs::exists(dir))return Status::Valid;
    for(auto& item:fs::directory_iterator(dir)){
        if(item.path().extension()!=".pulvisstatus")continue;
        Decision record;
        auto code=checkDecision(read(item.path()),keys,record);
        if(code!=Status::Valid)return code;
        if(record.id!=id||record.key!=key||item.path().stem()!=std::to_string(record.revision))
            return Status::Damaged;
        if(record.revision>result.revision)result=record;
    }
    return result.revoked?Status::Revoked:Status::Valid;
}
}
fs::path Manager::file()const{return testFile.empty()?location():testFile;}
std::string_view Manager::keys()const{return testFile.empty()?std::string_view(trustedKeys):std::string_view(keyring);}
void Manager::initialize(){
    binding.clear();
    try{
        auto id=file().parent_path()/"installation.id";
        if(!fs::exists(id))save(id,randomId(),true);
        binding=bindComputer(read(id),computerName());
        if(binding.empty())message=Status::Storage;
    }catch(...){message=Status::Storage;}
}
std::string Manager::activationCode()const{
    if(binding.size()!=65)return {};
    auto device=deviceIdentity();
    if(device.empty())return {};
    auto code=bindComputer(binding.substr(0,32),"device/3\n"+device);
    return code.size()==65?binding+code.substr(32):std::string{};
}
void Manager::load(){
    current={};message=Status::Personal;
    initialize();
    try{
        auto path=file();
        if(!fs::exists(path))return;
        auto bytes=read(path);
        if(bytes=="emerging\n")current.status=Status::Emerging;
        else {
            current=verify(bytes,keys(),std::time(nullptr),activationCode());
            if(current.status==Status::Valid){
                Decision state;
                current.status=latest(path.parent_path()/"status"/current.id,keys(),current.id,current.signingKey,state);
            }
        }
    }catch(...){current.status=Status::Storage;}
}
bool Manager::hasCertificate() const{
    auto path=file();
    return fs::is_regular_file(path)&&fs::file_size(path)>10;
}
void Manager::applyUpdate(const std::string& bytes,bool remote){
    try{
        Decision update,old;
        auto checked=checkDecision(bytes,keys(),update);
        if(checked!=Status::Valid){message=checked;return;}
        if(remote&&(current.id!=update.id||current.signingKey!=update.key)){
            message=Status::Scope;return;
        }
        auto dir=file().parent_path()/"status"/update.id;
        auto previous=latest(dir,keys(),update.id,update.key,old);
        if(previous!=Status::Valid&&previous!=Status::Revoked){message=previous;return;}
        if(update.revision<=old.revision){message=Status::Stale;return;}
        auto dest=dir/(std::to_string(update.revision)+".pulvisstatus");
        save(dest,bytes,true);
        if(read(dest)!=bytes){message=Status::Storage;return;}
        load();message=Status::Updated;return;
    }catch(...){message=Status::Storage;}
}
void Manager::importFile(const fs::path& path){
    if(path.empty())return;
    try{
        if(path.extension()==".pulvisstatus"){
            auto bytes=read(path);
            applyUpdate(bytes,false);return;
        }
        if(path.extension()!=".pulvislicense"){message=Status::Damaged;return;}
        accept(read(path));
    }catch(...){message=Status::Storage;}
}
void Manager::accept(const std::string& data){
    try{
        initialize();
        auto parsed=verify(data,keys(),std::time(nullptr),activationCode());
        if(parsed.status!=Status::Valid){message=parsed.status;return;}
        Decision state;
        auto allowed=latest(file().parent_path()/"status"/parsed.id,keys(),parsed.id,parsed.signingKey,state);
        if(allowed!=Status::Valid){
            // Remember a re-imported revoked grant for later remote restoration.
            if(allowed==Status::Revoked&&!fs::exists(file())){save(file(),data,true);load();}
            message=allowed;return;
        }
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
std::string clipboardCode(){
    std::string code;
    code.reserve(64);
    if(!OpenClipboard(GetActiveWindow()))return {};
    auto h=GetClipboardData(CF_UNICODETEXT);
    if(h){
        auto n=GlobalSize(h)/sizeof(wchar_t);
        auto p=static_cast<const wchar_t*>(GlobalLock(h));
        if(p){
            for(size_t i=0;i<n&&i<=64&&p[i];++i){
                if(p[i]>127||i==64){code.clear();break;}
                code+=char(p[i]);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return code;
}
bool copyBinding(const std::string& value){
    auto text=wide(value);
    auto bytes=(text.size()+1)*sizeof(wchar_t);
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!memory)return false;
    auto ptr=GlobalLock(memory);
    if(!ptr){GlobalFree(memory);return false;}
    std::memcpy(ptr,text.c_str(),bytes);GlobalUnlock(memory);
    bool ok=false;
    if(OpenClipboard(GetActiveWindow())){
        ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory);
        CloseClipboard();
    }
    if(!ok)GlobalFree(memory);
    return ok;
}
fs::path pickCertificate(int language){
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=GetActiveWindow();
    dialog.lpstrFilter=L"Pulvis\0*.pulvislicense;*.pulvisstatus\0\0";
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
