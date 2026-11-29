#include "nfc_reader.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winscard.h>

#include <chrono>
#include <iomanip>
#include <sstream>
#include <vector>

namespace sillok {

namespace {

using FnEstablishContext = LONG(WINAPI*)(DWORD, LPCVOID, LPCVOID, LPSCARDCONTEXT);
using FnReleaseContext = LONG(WINAPI*)(SCARDCONTEXT);
using FnListReadersW = LONG(WINAPI*)(SCARDCONTEXT, LPCWSTR, LPWSTR, LPDWORD);
using FnGetStatusChangeW = LONG(WINAPI*)(SCARDCONTEXT, DWORD, LPSCARD_READERSTATEW, DWORD);
using FnConnectW = LONG(WINAPI*)(SCARDCONTEXT, LPCWSTR, DWORD, DWORD, LPSCARDHANDLE, LPDWORD);
using FnDisconnect = LONG(WINAPI*)(SCARDHANDLE, DWORD);
using FnTransmit = LONG(WINAPI*)(SCARDHANDLE, LPCSCARD_IO_REQUEST, LPCBYTE, DWORD,
                                 LPSCARD_IO_REQUEST, LPBYTE, LPDWORD);

struct WinSCardApi {
    HMODULE dll = nullptr;
    FnEstablishContext establish = nullptr;
    FnReleaseContext release = nullptr;
    FnListReadersW list_readers = nullptr;
    FnGetStatusChangeW get_status_change = nullptr;
    FnConnectW connect = nullptr;
    FnDisconnect disconnect = nullptr;
    FnTransmit transmit = nullptr;

    bool load() {
        dll = LoadLibraryW(L"winscard.dll");
        if (!dll) {
            return false;
        }
        establish = reinterpret_cast<FnEstablishContext>(GetProcAddress(dll, "SCardEstablishContext"));
        release = reinterpret_cast<FnReleaseContext>(GetProcAddress(dll, "SCardReleaseContext"));
        list_readers = reinterpret_cast<FnListReadersW>(GetProcAddress(dll, "SCardListReadersW"));
        get_status_change = reinterpret_cast<FnGetStatusChangeW>(GetProcAddress(dll, "SCardGetStatusChangeW"));
        connect = reinterpret_cast<FnConnectW>(GetProcAddress(dll, "SCardConnectW"));
        disconnect = reinterpret_cast<FnDisconnect>(GetProcAddress(dll, "SCardDisconnect"));
        transmit = reinterpret_cast<FnTransmit>(GetProcAddress(dll, "SCardTransmit"));

        return establish && release && list_readers && get_status_change &&
               connect && disconnect && transmit;
    }

    ~WinSCardApi() {
        if (dll) {
            FreeLibrary(dll);
        }
    }
};

std::string wide_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) {
        return "";
    }
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) {
        return "";
    }
    std::string out(static_cast<std::size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &out[0], len, nullptr, nullptr);
    return out;
}

std::string bytes_to_uid_hex(const BYTE* data, DWORD length) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0');
    for (DWORD i = 0; i < length; ++i) {
        if (i > 0) {
            oss << ':';
        }
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    }
    return oss.str();
}

}  // namespace

NfcReader::~NfcReader() {
    stop();
}

void NfcReader::start(TagCallback on_tag, StatusCallback on_status) {
    if (running_.exchange(true)) {
        return;
    }
    on_tag_ = std::move(on_tag);
    on_status_ = std::move(on_status);
    worker_ = std::thread(&NfcReader::worker_loop, this);
}

void NfcReader::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
}

void NfcReader::worker_loop() {
    auto report_status = [this](const std::string& msg) {
        if (on_status_) {
            on_status_(msg);
        }
    };

    WinSCardApi api;
    if (!api.load()) {
        report_status("Winlator/Wine 호환 모드 (PC/SC 드라이버 없음) — 상단 테스트/수동 NFC 태깅 사용 가능");
        return;
    }

    const SCARD_IO_REQUEST pci_t0{SCARD_PROTOCOL_T0, sizeof(SCARD_IO_REQUEST)};
    const SCARD_IO_REQUEST pci_t1{SCARD_PROTOCOL_T1, sizeof(SCARD_IO_REQUEST)};

    int fail_streak = 0;

    while (running_.load()) {
        SCARDCONTEXT ctx = 0;
        LONG rv = api.establish(SCARD_SCOPE_USER, nullptr, nullptr, &ctx);
        if (rv != SCARD_S_SUCCESS) {
            fail_streak++;
            if (fail_streak >= 3) {
                report_status("PC/SC 서비스 미실행 (Winlator/Wine 또는 리더기 미연결) — 테스트 태깅 사용 가능");
            } else {
                report_status("PC/SC 스마트카드 서비스 확인 중...");
            }
            for (int i = 0; i < 30 && running_.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            continue;
        }
        fail_streak = 0;

        DWORD readers_len = 0;
        rv = api.list_readers(ctx, nullptr, nullptr, &readers_len);
        if (rv != SCARD_S_SUCCESS || readers_len <= 1) {
            report_status("NFC 리더기(ACR122U 등)를 연결해 주세요. (수동 테스트 태깅 가능)");
            api.release(ctx);
            for (int i = 0; i < 20 && running_.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            continue;
        }

        std::vector<wchar_t> readers_buf(readers_len);
        rv = api.list_readers(ctx, nullptr, readers_buf.data(), &readers_len);
        if (rv != SCARD_S_SUCCESS) {
            api.release(ctx);
            continue;
        }

        std::wstring reader_name(readers_buf.data());
        report_status("NFC 리더기 연결됨: " + wide_to_utf8(reader_name) + " (카드를 대어 주세요)");

        SCARD_READERSTATEW state{};
        state.szReader = reader_name.c_str();
        state.dwCurrentState = SCARD_STATE_UNAWARE;

        bool card_was_present = false;

        while (running_.load()) {
            rv = api.get_status_change(ctx, 400, &state, 1);
            if (rv == SCARD_E_TIMEOUT) {
                continue;
            }
            if (rv != SCARD_S_SUCCESS) {
                break;
            }

            const bool card_present = (state.dwEventState & SCARD_STATE_PRESENT) != 0;
            state.dwCurrentState = state.dwEventState & ~SCARD_STATE_CHANGED;

            if (card_present && !card_was_present) {
                SCARDHANDLE card = 0;
                DWORD active_proto = 0;
                LONG conn_rv = api.connect(
                    ctx, reader_name.c_str(), SCARD_SHARE_SHARED,
                    SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1, &card, &active_proto);

                if (conn_rv == SCARD_S_SUCCESS) {
                    const BYTE get_uid_cmd[] = {0xFF, 0xCA, 0x00, 0x00, 0x00};
                    BYTE recv_buf[64]{};
                    DWORD recv_len = sizeof(recv_buf);
                    const SCARD_IO_REQUEST* pio_send =
                        (active_proto == SCARD_PROTOCOL_T0) ? &pci_t0 : &pci_t1;

                    LONG tx_rv = api.transmit(
                        card, pio_send, get_uid_cmd, sizeof(get_uid_cmd),
                        nullptr, recv_buf, &recv_len);

                    if (tx_rv == SCARD_S_SUCCESS && recv_len >= 2 &&
                        recv_buf[recv_len - 2] == 0x90 && recv_buf[recv_len - 1] == 0x00) {
                        std::string uid = bytes_to_uid_hex(recv_buf, recv_len - 2);
                        if (!uid.empty() && on_tag_) {
                            on_tag_(uid);
                        }
                    }
                    api.disconnect(card, SCARD_LEAVE_CARD);
                }
            }

            card_was_present = card_present;
        }

        api.release(ctx);
        for (int i = 0; i < 10 && running_.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

}  // namespace sillok

#else

namespace sillok {
NfcReader::~NfcReader() { stop(); }
void NfcReader::start(TagCallback, StatusCallback on_status) {
    running_.store(true);
    if (on_status) {
        on_status("Non-Windows 환경에서는 PC/SC 리더기가 비활성화됩니다.");
    }
}
void NfcReader::stop() { running_.store(false); }
void NfcReader::worker_loop() {}
}  // namespace sillok

#endif
