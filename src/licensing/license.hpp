#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <cstdint>

namespace pulvis::licensing {
inline constexpr char contactURL[]="mailto:njyutongz@gmail.com";
enum class Status { Personal, Emerging, Valid, Damaged, UnknownKey, BadSignature, Scope, Future, Expired, Storage, Schema, Binding };
struct Certificate {
    Status status = Status::Personal;
    std::string id, holder, type, scope, agreement;
    int64_t expires = 0;
};
Certificate verify(std::string_view file, std::string_view trustedKeys, int64_t now, std::string_view binding);
std::string bindComputer(std::string_view installation,std::string_view computer);
bool copyBinding(const std::string&);
std::wstring wide(const std::string& value);
struct Manager {
    Manager()=default;
    Manager(std::filesystem::path file,std::string keys):testFile(file),keyring(keys){}
    Certificate current;
    std::string binding;
    Status message = Status::Personal;
    void load();
    void initialize();
    std::string activationCode() const;
    void importFile(const std::filesystem::path&);
    void declareEmerging();
    void remove();
private:
    std::filesystem::path testFile;
    std::string keyring;
    std::filesystem::path file() const;
    std::string_view keys() const;
};
std::filesystem::path pickCertificate(int language);
void openTerms(int language);
void contact();
}
