# 청운실록 (靑雲實錄, CheongunSillok)

도서관 **청운마루**의 **청운지기**들을 위한 Windows x86_64 네이티브 NFC 출결·시간 관리 프로그램입니다.
Debian ARM64 환경에서 MinGW-w64 정적 크로스 컴파일을 지원합니다.

## 주요 기능
* PC/SC NFC 자동 출결 및 근무 시간 누적 계산 (ACR122U 등 WinSCard API 지원)
* 중복 태깅 방지(기본 60초) 및 미등록 카드 즉시 등록
* 청운지기 추가·수정·삭제·검색 및 테스트 태깅
* 엑셀 한글 깨짐 방지(UTF-8 BOM) CSV 내보내기
* 교대 인수인계 메모 및 종료 시 자동 백업

## Debian ARM64 크로스 컴파일
```bash
sudo apt update && sudo apt install -y g++-mingw-w64-x86-64-posix cmake
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
chmod +x build.sh && ./build.sh
```
