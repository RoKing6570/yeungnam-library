#include "nfc_reader.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winscard.h>

#include <chrono>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <vector>

namespace sillok {

namespace {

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

    while (running_.load()) {
        SCARDCONTEXT ctx = 0;
        LONG rv = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &ctx);
        if (rv != SCARD_S_SUCCESS) {
            report_status("PC/SC 스마트카드 서비스 대기 중... (수동/테스트 태깅 사용 가능)");
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }

        DWORD readers_len = 0;
        rv = SCardListReadersW(ctx, nullptr, nullptr, &readers_len);
        if (rv != SCARD_S_SUCCESS || readers_len <= 1) {
            report_status("NFC 리더기(ACR122U 등)를 연결해 주세요. (수동 테스트 가능)");
            SCardReleaseContext(ctx);
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }

        std::vector<wchar_t> readers_buf(readers_len);
        rv = SCardListReadersW(ctx, nullptr, readers_buf.data(), &readers_len);
        if (rv != SCARD_S_SUCCESS) {
            SCardReleaseContext(ctx);
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }

        std::wstring reader_name(readers_buf.data());
        report_status("NFC 리더기 연결됨: " + wide_to_utf8(reader_name) + " (카드를 대어 주세요)");

        SCARD_READERSTATEW state{};
        state.szReader = reader_name.c_str();
        state.dwCurrentState = SCARD_STATE_UNAWARE;

        bool card_was_present = false;

        while (running_.load()) {
            rv = SCardGetStatusChangeW(ctx, 500, &state, 1);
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
                LONG conn_rv = SCardConnectW(
                    ctx, reader_name.c_str(), SCARD_SHARE_SHARED,
                    SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1, &card, &active_proto);

                if (conn_rv == SCARD_S_SUCCESS) {
                    const BYTE get_uid_cmd[] = {0xFF, 0xCA, 0x00, 0x00, 0x00};
                    BYTE recv_buf[64]{};
                    DWORD recv_len = sizeof(recv_buf);
                    const SCARD_IO_REQUEST* pio_send =
                        (active_proto == SCARD_PROTOCOL_T0) ? SCARD_PCI_T0 : SCARD_PCI_T1;

                    LONG tx_rv = SCardTransmit(
                        card, pio_send, get_uid_cmd, sizeof(get_uid_cmd),
                        nullptr, recv_buf, &recv_len);

                    if (tx_rv == SCARD_S_SUCCESS && recv_len >= 2 &&
                        recv_buf[recv_len - 2] == 0x90 && recv_buf[recv_len - 1] == 0x00) {
                        std::string uid = bytes_to_uid_hex(recv_buf, recv_len - 2);
                        if (!uid.empty() && on_tag_) {
                            on_tag_(uid);
                        }
                    }
                    SCardDisconnect(card, SCARD_LEAVE_CARD);
                }
            }

            card_was_present = card_present;
        }

        SCardReleaseContext(ctx);
        if (running_.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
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
