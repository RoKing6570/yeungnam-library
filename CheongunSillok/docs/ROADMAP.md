# 청운실록 (靑雲實錄) v3.0 — 단계별 개발 로드맵 & 체크리스트 (`ROADMAP.md`)

> **원칙**: 한 번에 모든 기능을 넣지 않고, **엔진(껍데기) → 인프라(저장·NFC·트레이) → 기능 모듈 1개씩 → 안정화** 순서로 검증하며 쌓아 올립니다.

## Phase 0: 현황 파악 및 설계 확정 *(완료)*
- [x] 도서관 운영 시간(`09:00~16:20`, 점심 `12:20~13:23`), 월요일 전원출근·맞교대 규칙 확정
- [x] 듀얼 모니터 구조(안쪽 관리자 풀스크린/트레이 + 바깥쪽 학생용 가로형 디스플레이) 확정
- [x] 디자인 시스템(따뜻한 서재 라이트/다크, 접이식 사이드바, 정제된 벡터 아이콘) 확정
- [x] `SPEC.md`, `ROADMAP.md`, `ARCHITECTURE.md`, `DESIGN_SYSTEM.md` 문서화

## Phase 1: 청운 코어 엔진 & 디자인 시스템 제작 *(기능 0개, 껍데기 완성)*
- [ ] `third_party/imgui/` (Dear ImGui + Win32/OpenGL2 백엔드) 정적 빌드 통합
- [ ] `engine/theme.hpp/.cpp`: 따뜻한 서재 라이트 / 깊은 서재 다크 테마 + `config.ini` 영구 저장
- [ ] `engine/icons.hpp`: 세련되고 절제된 벡터 아이콘 렌더러
- [ ] `engine/ui_kit.hpp/.cpp`: 공통 카드, 뱃지, 토스트 알림, 모달 다이얼로그, 표 컴포넌트
- [ ] `engine/logger.hpp/.cpp`: 날짜별 상세 파일 로그(`logs/`) + 내장 진단 콘솔 뷰
- [ ] `engine/module.hpp` & `engine/app.cpp`: `IModule` 인터페이스, 좌측 접이식 사이드바 라우터, `EventBus`
- [ ] `modules/home/` (빈 대시보드 프리뷰) & `modules/_template/` (후배용 새 모듈 템플릿)
- [ ] GitHub Actions 상시 자동 빌드 통과 및 Winlator/Windows 실행 확인

## Phase 2: 인프라 계층 구축 (암호화 DB · NFC · 트레이 · 듀얼모니터)
- [ ] `infra/database.hpp/.cpp`: SQLite3 내장 + 암호화 계층 + 원자적 커밋 + 자동 백업
- [ ] `infra/nfc_manager.hpp/.cpp`: `INfcProvider` 인터페이스, Windows PC/SC 동적 로더, Winlator 모의 태깅기
- [ ] `infra/tray_host.hpp/.cpp`: Windows 시작 시 자동 실행 등록, 시스템 트레이 상주, 2초 우측 하단 토스트 알림
- [ ] `infra/display_window.hpp/.cpp`: 2번째 모니터 자동 감지 및 학생용 전체화면 창 관리
- [ ] `infra/auth.hpp/.cpp`: 사서 선생님 마스터 NFC 카드 복구 훅

## Phase 3: 기능 모듈 순차 적층 (한 번에 1모듈씩)
- [ ] **Phase 3-1 (`modules/members/`)**: 청운지기 명단 CRUD, 예시 학생 시드, 학년도 일괄 초기화
- [ ] **Phase 3-2 (`modules/attendance/`)**: NFC 60초 쿨다운 출퇴근 기록, 맞교대(대타) 지정 및 `"대타처리됨"`, 미퇴근 수동 보정
- [ ] **Phase 3-3 (`modules/duty_stats/`)**: 월요일 전원/화~금 당번표, 미출근 사유 체크, 월별 누적·출석률 통계, UTF-8 BOM 엑셀 CSV 내보내기
- [ ] **Phase 3-4 (`modules/student_display/`)**: 2번째 모니터용 이달의 추천 도서 슬라이드(독서로/ISBN 확장), 도서관 행사 안내, 휴관 전환

## Phase 4: 졸업 대비 최종 안정화 & 후배 인수인계
- [ ] Windows 실제 PC + ACR122U 실기기 + Winlator 통합 테스트
- [ ] 후배 개발자용 실습 가이드 최종 검수 및 v3.0 릴리즈 배포
