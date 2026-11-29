#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace sillok {

// PC/SC (WinSCard) 기반 NFC 카드 리더기 워커 (ACR122U 등 표준 CCID 리더기 지원)
class NfcReader {
public:
    using TagCallback = std::function<void(const std::string& uid)>;
    using StatusCallback = std::function<void(const std::string& status_msg)>;

    NfcReader() = default;
    ~NfcReader();

    NfcReader(const NfcReader&) = delete;
    NfcReader& operator=(const NfcReader&) = delete;

    void start(TagCallback on_tag, StatusCallback on_status);
    void stop();
    bool is_running() const { return running_.load(); }

private:
    void worker_loop();

    std::atomic<bool> running_{false};
    std::thread worker_;
    TagCallback on_tag_;
    StatusCallback on_status_;
};

}  // namespace sillok
