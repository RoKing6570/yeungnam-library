#include "storage.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

int main() {
    const std::string test_dir = "tmp_test_data";
    std::error_code ec;
    fs::remove_all(test_dir, ec);

    sillok::DataStore store(test_dir);
    assert(store.load());

    sillok::Member m;
    m.name = "김청운";
    m.student_id = "20260101";
    m.department = "2학년 3반";
    m.role = "부장";
    m.phone = "010-1234-5678";
    m.nfc_uid = "04a23b1c";
    int id = store.add_member(m);
    assert(id == 1);

    auto found = store.find_by_uid("04:A2:3B:1C");
    assert(found.has_value());
    assert(found->name == "김청운");

    std::time_t t0 = 1764400000;
    auto r1 = store.handle_nfc_tap("04:A2:3B:1C", t0);
    assert(r1.action == sillok::TapAction::CheckedIn);

    auto r2 = store.handle_nfc_tap("04:A2:3B:1C", t0 + 15);
    assert(r2.action == sillok::TapAction::Debounced);

    auto r3 = store.handle_nfc_tap("04:A2:3B:1C", t0 + 90 * 60);
    assert(r3.action == sillok::TapAction::CheckedOut);
    assert(r3.duration_minutes == 90);

    auto r4 = store.handle_nfc_tap("DE:AD:BE:EF", t0 + 100);
    assert(r4.action == sillok::TapAction::UnregisteredCard);

    auto summaries = store.list_member_summaries("청운");
    assert(summaries.size() == 1);
    assert(summaries[0].total_minutes == 90);
    assert(!summaries[0].is_working);

    assert(store.export_attendance_csv(test_dir + "/attendance.csv"));
    assert(store.export_summary_csv(test_dir + "/summary.csv"));
    assert(store.save_handover_note("신착도서 20권 라벨링 완료. 내일 오후 서가 정리 부탁합니다."));
    assert(store.create_backup());

    sillok::DataStore reloaded(test_dir);
    assert(reloaded.load());
    auto reloaded_summaries = reloaded.list_member_summaries();
    assert(reloaded_summaries.size() == 1);
    assert(reloaded_summaries[0].total_minutes == 90);
    assert(reloaded.get_handover_note().find("신착도서") != std::string::npos);

    auto edit_m = reloaded.get_member(id).value();
    edit_m.role = "명예지기";
    assert(reloaded.update_member(edit_m));
    assert(reloaded.get_member(id)->role == "명예지기");
    assert(reloaded.delete_member(id));
    assert(reloaded.list_member_summaries().empty());

    fs::remove_all(test_dir, ec);
    std::cout << "[PASS] 청운실록 핵심 저장소 및 NFC 출결 로직 테스트 모두 통과!\n";
    return 0;
}
