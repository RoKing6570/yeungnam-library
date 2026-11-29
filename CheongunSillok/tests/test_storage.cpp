#include "storage.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

int main() {
    const std::string test_dir = "tmp_test_data_v2";
    std::error_code ec;
    fs::remove_all(test_dir, ec);

    sillok::DataStore store(test_dir);
    assert(store.load());

    std::time_t t_now = std::time(nullptr);
    std::string today_wd = sillok::DataStore::weekday_korean(t_now);

    sillok::Member m;
    m.name = "김청운";
    m.student_id = "20260101";
    m.department = "문헌정보학과";
    m.role = "부장";
    m.phone = "010-1234-5678";
    m.nfc_uid = "04a23b1c";
    m.duty_day = today_wd;
    m.duty_start = "00:00";
    int id = store.add_member(m);
    assert(id == 1);

    auto r1 = store.handle_nfc_tap("04:A2:3B:1C", t_now);
    assert(r1.action == sillok::TapAction::CheckedIn);

    auto r_dup = store.handle_nfc_tap("04:A2:3B:1C", t_now + 10);
    assert(r_dup.action == sillok::TapAction::Debounced);

    auto unclosed = store.list_unclosed_records();
    assert(unclosed.size() == 1);
    assert(store.fix_unclosed_record(unclosed[0].record_id, 120, "퇴근 누락 보정"));
    assert(store.list_unclosed_records().empty());

    auto r_sub_in = store.handle_nfc_tap("04:A2:3B:1C", t_now + 3600, "이마루");
    assert(r_sub_in.action == sillok::TapAction::CheckedIn);
    auto r_sub_out = store.handle_nfc_tap("04:A2:3B:1C", t_now + 7200);
    assert(r_sub_out.action == sillok::TapAction::CheckedOut);
    assert(r_sub_out.duration_minutes == 60);

    auto duty = store.get_duty_status_for_date(t_now);
    assert(duty.size() == 1);
    auto summaries = store.list_member_summaries();
    assert(summaries.size() == 1);
    assert(summaries[0].total_minutes == 180);
    assert(summaries[0].substitute_count == 1);

    sillok::DailyLibraryLog dlog = store.get_daily_log();
    dlog.visitor_count = 42;
    dlog.chk_lights_hvac = true;
    dlog.chk_shelves = true;
    assert(store.save_daily_log(dlog));
    auto dlog_reloaded = store.get_daily_log(dlog.date_str);
    assert(dlog_reloaded.visitor_count == 42);
    assert(dlog_reloaded.chk_lights_hvac && dlog_reloaded.chk_shelves);

    sillok::LibraryDeskItem item;
    item.category = "희망도서";
    item.title = "클린 코드";
    item.requester = "박도서";
    int did = store.add_desk_item(item);
    assert(did == 1);
    assert(store.toggle_desk_item(did));
    assert(store.list_desk_items()[0].completed);

    assert(!store.quick_export_csv_bundle().empty());
    assert(store.verify_admin_pin("1234"));
    store.set_admin_pin("9876");
    assert(store.verify_admin_pin("9876"));

    fs::remove_all(test_dir, ec);
    std::cout << "[PASS] 청운실록 v2.0 전체 기능 단위 테스트 통과!\n";
    return 0;
}
