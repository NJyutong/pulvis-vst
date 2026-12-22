#include "license.hpp"
#include "monocypher-ed25519.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <codecvt>
#include <locale>
#include <vector>
#include <climits>
#ifndef PULVIS_VERSION
#error Define PULVIS_VERSION from the project version
#endif

namespace pulvis::licensing {
using View=std::string_view;
std::wstring wide(const std::string& value) {
#if WCHAR_MAX <= 65535
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.from_bytes(value);
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(value);
#endif
}
namespace {
bool token(View v) {
    return !v.empty() && v.size()<=64 &&
        v.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==View::npos;
}
bool number(View v,int64_t& n) {
    if(v.empty()||v.size()>12||(v.size()>1&&v.front()=='0')||v.find_first_not_of("0123456789")!=View::npos)return false;
    return std::from_chars(v.data(),v.data()+v.size(),n).ec==std::errc{};
}
int64_t version(View v) {
    int64_t r=0;
    for(int i=0;i<3;i++){
        auto end=v.find('.');
        int64_t n;
        if((end==View::npos)!=(i==2)||!number(v.substr(0,end),n)||n>65535)return -1;
        r=r*65536+n;
        if(i<2)v.remove_prefix(end+1);
    }
    return r;
}
template<size_t N> bool hex(View s,std::array<uint8_t,N>& out) {
    if(s.size()!=2*N||s.find_first_not_of("0123456789abcdef")!=View::npos)return false;
    for(size_t i=0;i<N;i++) {
        unsigned n=0;
        std::from_chars(s.data()+2*i,s.data()+2*i+2,n,16);
        out[i]=static_cast<uint8_t>(n);
    }
    return true;
}
bool holderOK(View v){
    if(v.empty()||v.size()>160||v.front()==' '||v.back()==' ')return false;
    try {
        std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> converter;
        auto u=converter.from_bytes(v.data(),v.data()+v.size());
        if(converter.to_bytes(u)!=v)return false;
        for(auto c:u)if(c<32||(c>=127&&c<=159)||(c>=0xd800&&c<=0xdfff)||
            (c>=0x2028&&c<=0x202e)||(c>=0x2066&&c<=0x2069)||c==0xfeff)return false;
        return true;
    } catch(...) {return false;}
}
}
std::string bindComputer(View installation,View computer){
    std::array<uint8_t,16> id;
    if(!hex(installation,id)||computer.empty())return {};
    auto message="pulvis-vst/installation/2\n"+std::string(installation)+"\n"+std::string(computer);
    uint8_t digest[64];
    crypto_sha512(digest,reinterpret_cast<const uint8_t*>(message.data()),message.size());
    std::string result=std::string(installation)+".";
    constexpr char digits[]="0123456789abcdef";
    for(size_t i=0;i<16;++i){
        result+=digits[digest[i]>>4];result+=digits[digest[i]&15];
    }
    return result;
}
Status checkDecision(View data,View keys,Decision& out){
    std::array<View,6> fields;
    auto rest=data;
    for(auto& f:fields){
        auto pos=rest.find('\n');
        if(pos==View::npos)return Status::Damaged;
        f=rest.substr(0,pos);
        rest.remove_prefix(pos+1);
    }
    auto [schema,key,id,revision,action,signature]=fields;
    std::array<uint8_t,16> serial;
    std::array<uint8_t,64> sig;
    std::array<uint8_t,32> pub;
    int64_t n=0;
    if(!rest.empty()||schema!="pulvis-status/1"||!token(key)||!hex(id,serial)||
       !number(revision,n)||n<1||(action!="revoke"&&action!="restore")||!hex(signature,sig))
        return Status::Damaged;
    bool found=false;
    while(!keys.empty()){
        auto end=keys.find(';');
        auto pair=keys.substr(0,end);
        auto sep=pair.find('=');
        if(sep!=View::npos&&pair.substr(0,sep)==key){
            if(found||!hex(pair.substr(sep+1),pub))return Status::UnknownKey;
            found=true;
        }
        if(end==View::npos)break;
        keys.remove_prefix(end+1);
    }
    if(!found)return Status::UnknownKey;
    if(crypto_ed25519_check(sig.data(),pub.data(),reinterpret_cast<const uint8_t*>(data.data()),
        data.size()-signature.size()-1)!=0)return Status::BadSignature;
    out={std::string(id),std::string(key),n,action=="revoke"};
    return Status::Valid;
}
Certificate verify(View file,View keys,int64_t now,View binding){
    auto error=[](Status status){Certificate result;result.status=status;return result;};
    if(file.empty()||file.size()>4096||file.back()!='\n')return error(Status::Damaged);
    View rest=file;
    if(file.substr(0,16)=="pulvislicense/1\n"||file.substr(0,16)=="pulvislicense/2\n")return error(Status::Schema);
    std::array<View,14> fields;
    for(auto& f:fields){
        auto end=rest.find('\n');
        if(end==View::npos)return error(Status::Damaged);
        f=rest.substr(0,end);
        rest.remove_prefix(end+1);
    }
    auto [schema,key,id,holder,type,product,scope,issued,expires,agreement,lo,hi,device,signature]=fields;
    if(!token(key))return error(Status::Damaged);
    const bool online=schema=="pulvislicense/4";
    if(!online&&schema!="pulvislicense/3")return error(Status::Schema);
    if(!online&&!rest.empty())return error(Status::Damaged);
    std::array<uint8_t,64> sig;
    std::array<uint8_t,32> pub;
    std::array<uint8_t,16> serial;
    if(!hex(signature,sig)||!hex(id,serial))return error(Status::Damaged);
    bool found=false;
    while(!keys.empty()){
        auto end=keys.find(';');
        auto pair=keys.substr(0,end);
        auto sep=pair.find('=');
        if(sep!=View::npos&&pair.substr(0,sep)==key){
            if(found||!hex(pair.substr(sep+1),pub))return error(Status::UnknownKey);
            found=true;
        }
        if(end==View::npos)break;
        keys.remove_prefix(end+1);
    }
    if(!found)return error(Status::UnknownKey);
    if(crypto_ed25519_check(sig.data(),pub.data(),reinterpret_cast<const uint8_t*>(file.data()),
                            file.size()-rest.size()-signature.size()-1)!=0)return error(Status::BadSignature);
    if(online){
        // The root signs the exact commercial grant and its delegated public key.
        // The delegated signature covers that whole grant plus all three identifiers.
        if(rest.size()!=98+1+128+1||rest[98]!='\n'||!hex(device,pub)||!hex(rest.substr(99,128),sig))
            return error(Status::Damaged);
        if(crypto_ed25519_check(sig.data(),pub.data(),reinterpret_cast<const uint8_t*>(file.data()),
                                file.size()-129)!=0)return error(Status::BadSignature);
        device=rest.substr(0,98);
    }
    if(device.size()!=98||device[65]!='.'||device[32]!='.'||!hex(device.substr(0,32),serial)||
       !hex(device.substr(33,32),serial)||!hex(device.substr(66),serial)||device!=binding)return error(Status::Binding);
    int64_t start=0,stop=0;
    if(!holderOK(holder)||!token(agreement)||!number(issued,start)||start<1||start>253402300799LL||
       (!expires.empty()&&(!number(expires,stop)||stop<=start||stop>253402300799LL)))return error(Status::Damaged);
    auto min=version(lo),max=version(hi),running=version(PULVIS_VERSION);
    auto split=scope.find(':');
    if(online&&type!="artist"&&type!="project")return error(Status::Scope);
    if(product!="pulvis-vst"||min<0||running<min||running>max||split==View::npos||
       scope.substr(0,split)!=type||!token(scope.substr(split+1))||
       (type!="project"&&type!="artist"&&type!="studio"&&type!="enterprise"&&type!="oem"))return error(Status::Scope);
    if(start>now)return error(Status::Future);
    if(stop&&now>=stop)return error(Status::Expired);
    return {Status::Valid,std::string(id),std::string(holder),std::string(type),std::string(scope),std::string(agreement),stop,std::string(key)};
}
}
