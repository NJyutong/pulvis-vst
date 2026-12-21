#include "sync.hpp"
#include "monocypher-ed25519.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#endif

namespace pulvis::licensing {
namespace {
constexpr char host[]="pulvis-status-625a67a.cnquake-relay-13897-0091c9.workers.dev";
std::atomic<unsigned> generation{0};
#ifdef _WIN32
struct Internet {
    HINTERNET h;
    ~Internet(){if(h)WinHttpCloseHandle(h);}
};
#else
size_t receive(char* data,size_t n,size_t count,void* context){
    auto& text=*static_cast<std::string*>(context);
    if(!n||count>(512-text.size())/n)return 0;
    try{text.append(data,n*count);}catch(...){return 0;}
    return n*count;
}
#endif
}
std::string statusPath(const std::string& id){
    auto msg="pulvis-sync/1\n"+id;
    uint8_t hash[64];
    crypto_sha512(hash,reinterpret_cast<const uint8_t*>(msg.data()),msg.size());
    std::string path="/v1/";
    constexpr char digits[]="0123456789abcdef";
    for(unsigned i=0;i<32;++i){path+=digits[hash[i]>>4];path+=digits[hash[i]&15];}
    return path;
}
std::string fetchStatus(const std::string& id){
    std::string result;
#ifdef _WIN32
    Internet session{WinHttpOpen(L"PulvisStatus/1",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0)};
    if(!session.h||!WinHttpSetTimeouts(session.h,1500,1500,1500,2000))return {};
    Internet server{WinHttpConnect(session.h,wide(host).c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!server.h)return {};
    Internet req{WinHttpOpenRequest(server.h,L"GET",wide(statusPath(id)).c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH)};
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD disabled=WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES;
    if(!req.h||!WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))||
       !WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))||
       !WinHttpSendRequest(req.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(req.h,nullptr))return {};
    DWORD code=0,len=sizeof(code);
    if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&len,nullptr)||code!=200)return {};
    char buf[513];DWORD used=0;
    auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    for(;;){
        if(std::chrono::steady_clock::now()>end||!WinHttpReadData(req.h,buf,sizeof(buf),&used))return {};
        if(!used)break;
        if(result.size()+used>512)return {};
        result.append(buf,used);
    }
#else
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c)return {};
    auto url=std::string("https://")+host+statusPath(id);
    if(curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str())||
       curl_easy_setopt(c.get(),CURLOPT_NOSIGNAL,1L)||
       curl_easy_setopt(c.get(),CURLOPT_TIMEOUT_MS,4000L)||
       curl_easy_setopt(c.get(),CURLOPT_FOLLOWLOCATION,0L)||
       curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,receive)||
       curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&result)||
       curl_easy_perform(c.get()))return {};
    long code=0;
    if(curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&code)||code!=200)return {};
#endif
    return result;
}
unsigned syncGeneration() noexcept{return generation.load();}
struct Sync {
    std::mutex mutex;
    std::condition_variable cv;
    bool stop=false;
    std::thread worker;
    Sync():worker([this]{run();}){}
    ~Sync(){
        {std::lock_guard guard(mutex);stop=true;}
        cv.notify_one();
        worker.join();
    }
    void run() noexcept{
        using namespace std::chrono;
        std::unique_lock lock(mutex);
        auto next=steady_clock::now();
        std::string last;
        Status previous=Status::Personal;
        while(!cv.wait_for(lock,seconds(2),[this]{return stop;})){
            lock.unlock();
            try{
                Manager m;
                if(m.hasCertificate())m.load();
                if((m.current.status==Status::Valid||m.current.status==Status::Revoked)&&
                   (m.current.id!=last||steady_clock::now()>=next)){
                    next=steady_clock::now()+minutes(5);
                    auto data=fetchStatus(m.current.id);
                    if(!data.empty())m.applyUpdate(data,true);
                }
                if(previous!=m.current.status||last!=m.current.id){
                    previous=m.current.status;last=m.current.id;++generation;
                }
            }catch(...){}
            lock.lock();
            if(cv.wait_for(lock,seconds(13),[this]{return stop;}))break;
        }
    }
};
std::shared_ptr<Sync> subscribe() noexcept{
    try{
        static std::mutex guard;
        static std::weak_ptr<Sync> running;
        std::lock_guard lock(guard);
        auto sync=running.lock();
        if(!sync){sync=std::make_shared<Sync>();running=sync;}
        return sync;
    }catch(...){return {};}
}
}
