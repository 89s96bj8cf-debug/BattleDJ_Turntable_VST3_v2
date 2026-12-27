# 💿 BattleDJ Turntable v2 — 2-Deck 배틀 턴테이블 VST3 플러그인

**Technics SL-1200MK2 감성의 턴테이블**을 **진짜 2-Deck 배틀 DJ 구조**로 확장한 C++ / JUCE 8.0.15 플러그인입니다.
`Zombie (feat. DRIP TARKO)` 2-Deck 배틀 루틴(`Zombie_BattleDJ_Routine.json`)의 실제 워크플로 —
**Deck A 그루브 위에 Deck B 핫큐 8개로 쪼개 찍기 + 앞뒤 스크래치 + HPF 스윕 + 테이프 브레이크 + 1/8 에코아웃** —
을 플러그인 안에서 한 번에 할 수 있습니다.

- **회사 / 제작**: `HaedamAudio` (`HdAm`)
- **플러그인 이름**: `BattleDJ Turntable v2` (플러그인 코드 `Bdv2`)
- **형식**: VST3 (64-bit) + Standalone.exe · **버전 2.0.0**
- **크기**: 에디터 **920 × 580** 고정
- **프레임워크**: JUCE 8.0.15 (CMake `FetchContent`, C++17) · `JUCE_USE_MP3AUDIOFORMAT=1`

> v1(`BattleDJ_Turntable_VST3`, 780×520 단일 덱)은 그대로 두었고, 이 프로젝트는 별도의 **v2**입니다.

---

## 1. v2에서 새로 생긴 것

| 구분 | 기능 | 내용 |
|---|---|---|
| **Deck A** (Groove / Main) | 소스 | **`LIVE PASS`** (호스트 입력을 그대로 통과) 또는 **`LOADED TRACK`** (불러온 파일 재생, 전체 루프) |
| | **HPF Sweep** | 2차 공진 하이패스 필터, **38 Hz → 3.6 kHz** 로그 스윕 (Q 1.05), `DECK A HPF` 노브 |
| | **Beat Mute / Duck** | 호스트 BPM에 동기된 **"&" 16분음표(박의 0.5~0.75 구간)**에서 Deck A를 물리는 배틀 컷. 깊이 0~100 % (`BEAT DUCK` 노브, 기본 58 % = 약 −7.5 dB) |
| | **Tape Brake** | **240 ms** 부드러운 감속 정지 (`speed = (1−t)^1.7`). Live Pass에서도 롤링 링 버퍼를 되감아 실제 테이프 스톱 소리를 냅니다 |
| **Deck B** (Scratch) | 소스 | `AHH FORMANT`(내장 "아~" 보컬 루프) · `LIVE CAPTURE`(입력 최대 2.5초 캡처) · **`LOADED FILE`** (WAV / AIFF / FLAC / MP3 / OGG, `juce::AudioFormatManager`) |
| | **스크래치 엔진** | 4점 Hermite(Catmull-Rom) 큐빅 보간, 앞/뒤 재생 모두 지원 |
| | **8 Hot Cue (`C1`–`C8`)** | Deck B 스크래치 앵커를 정확한 샘플 오프셋으로 즉시 점프. **패드 누르는 동안 핫큐 원샷 스탭 재생**(놓으면 제자리로 복귀) |
| | **MIDI 노트 트리거** | **`36`–`43` (C1–G1)** = `C1`–`C8`. 샘플 정확도로 처리 |
| | **SET 기능** | 패드 **우클릭** 또는 상단 **`SET CUE`** 버튼을 누른 뒤 패드 클릭 → 현재 Deck B 위치를 그 큐로 저장 |
| | **JSON Blueprint Import** | **`LOAD JSON`** 버튼으로 루틴 설계도(`bpm` + `hot_cues[{time_sec, name, ...}]`)를 읽어 **BPM + 8개 핫큐 이름·타임스탬프**를 한 번에 세팅 (`juce::JSON::parse` 기반) |
| | **1/8 Echo-Out** | 호스트 BPM 동기 **1/8 노트 피드백 딜레이** (`ECHO OUT` 토글 + `ECHO 1/8` 믹스 노브). 크로스페이더로 컷해도 8분음표 간격으로 잔향이 자연스럽게 사라짐 |
| | **휴먼 스크래치 패턴 6종** | `Manual`, `Baby`, `Chirp`, `Transform`, `1-Click Flare`, `Orbit` — **8분 · 3연음 · 16분 계열만** 사용, 64분/128분 가속 지퍼롤 없음 |
| **프리셋 6종** | | `Zombie Groove Tease`, `Back-Half Scratch Break`, `90s Boom Bap Chirp`, `Clean 1-Click Flare`, `Tape Stop Echo-Out`, `Clean Manual Scratch` |
| **믹서** | | 배틀 크로스페이더 (Deck B 컷, 1.2 ms 클릭 프리 게이트), 마스터 `MASTER GAIN`, `MANUAL BPM`(40–220) + `SYNC TO HOST` |

---

## 2. 디자인 (v1 감성 그대로 + 2-Deck 확장)

| 파트 | 색상 / 위치 |
|---|---|
| 데크 바디 | 매트 차콜 `#181A1E` |
| 플래터 베젤 | 브러시드 크롬 `#F3F4F6` → `#D1D5DB` → `#9CA3AF`, 스트로브 도트 링 회전 |
| 바이닐 | 파스텔 라벤더 `#C49AE8` / `#B380DE`, 실크 쉰 `#DFC2F7`, 동심 그루브 `#9A6BC2` |
| 센터 라벨 | 매트 블랙 `#141518` + 크롬 스핀들, `BATTLE DJ` / `DECK B · 45 RPM` |
| 큐테이프 | 코발트 블루 `#2563EB` 스트립 — 레코드와 함께 회전 |
| 스트로브/파워 LED | 클래식 레드 `#EF4444` (모터 상태에 따라 밝아짐) |
| 퍼포먼스 패드 | 6 패턴 패드(버터·라벤더·민트·스카이·코랄·핑크) + **8 Hot Cue 패드** (파스텔 8색) |
| 배틀 크로스페이더 | 실버 캡 + 코발트 블루 컷 LED + 컷 임계점 마커 |
| 레이아웃 | 왼쪽: Deck B 턴테이블 · 오른쪽: 파일/노브 2줄(4+4)/Deck A·B 소스/패턴 패드/핫큐 패드/크로스페이더/퀵 스타트 · 왼쪽 아래: 블루프린트 상태 패널 |

---

## 3. 폴더 구성

```
BattleDJ_Turntable_VST3_v2/
├─ CMakeLists.txt                               # JUCE 8.0.15 FetchContent + VST3/Standalone 타깃 (버전 2.0.0)
├─ Build_VST3.cmd                               # (B) 집 PC 로컬 원클릭 빌드 (MSVC)
├─ README_KO.md                                 # 이 문서
├─ .github/workflows/build-windows-vst3.yml     # (A) GitHub Actions 클라우드 빌드
├─ .gitignore
└─ Source/
   ├─ PluginProcessor.h / .cpp                  # APVTS 18 파라미터, 2-Deck DSP, 핫큐/JSON/오디오 파일 로드, 프리셋 6종
   └─ PluginEditor.h / .cpp                     # 920×580 커스텀 juce::Graphics UI (턴테이블 + 핫큐 패드 8 + 컨트롤)
```

---

## 4. 빌드 방법 A — 클라우드 1클릭 빌드 (GitHub Actions, 내 PC에 Visual Studio 불필요)

GitHub 계정만 있으면 됩니다. 무료 계정 + Public 저장소 기준 1회 빌드 약 8~15분(첫 JUCE 컴파일 포함).

### A-1. 이 폴더를 GitHub 저장소에 올리기

```bash
cd BattleDJ_Turntable_VST3_v2
git init
git add .
git commit -m "BattleDJ Turntable v2 (VST3)"
git branch -M main
git remote add origin https://github.com/<내계정>/BattleDJ_Turntable_VST3_v2.git
git push -u origin main
```

> GitHub 웹사이트로 올릴 때는 `.github` 숨김 폴더가 빠지기 쉽습니다. 저장소에서 **Add file → Create new file**로 파일 이름 `.github/workflows/build-windows-vst3.yml`을 정확히 입력해 붙여넣으세요.

### A-2. Actions 실행 및 다운로드

1. 저장소 **Actions** 탭 → **Build Windows VST3** → **Run workflow** → Branch `main` → **Run workflow**
2. 초록 체크 후 실행을 클릭 → **Artifacts**에서
   - **`BattleDJ_Turntable_VST3_v2_Windows`** ← 이걸 다운로드 (zip)
   - `BattleDJ_Turntable_v2_Standalone_Windows` ← DAW 없이 먼저 들어보고 싶을 때 (선택)
3. zip을 풀면 **`BattleDJ_Turntable_v2.vst3` 폴더**가 통째로 들어 있습니다.

---

## 5. 빌드 방법 B — 집 PC 로컬 빌드 (`Build_VST3.cmd`)

### B-1. 준비물 (Windows 10/11 64-bit)

1. **Visual Studio 2022 Community 또는 Build Tools** — **Desktop development with C++** 워크로드 (+ 구성 요소 **C++ CMake tools for Windows**)
2. **CMake 3.22 이상** (PATH 등록)
3. **인터넷 연결** — 첫 빌드에 JUCE 8.0.15를 GitHub에서 자동 다운로드(약 30 MB)
4. 여유 디스크 약 2 GB

### B-2. 실행

1. 폴더를 `C:\BattleDJ_Turntable_VST3_v2` 처럼 **영문 경로**에 둡니다.
2. **`Build_VST3.cmd` 더블클릭** — `[1/3]` CMake configure → `[2/3]` Release 빌드(`BattleDJ_Turntable_v2_VST3`, `BattleDJ_Turntable_v2_Standalone`) → `[3/3]` `dist\` 로 복사
3. 결과:

```
dist\BattleDJ_Turntable_v2.vst3            ← 설치할 VST3 폴더
dist\BattleDJ_Turntable_v2_Standalone.exe  ← 독립 실행 테스트용
```

- 기본 제너레이터 실패 시 자동으로 `-G "Visual Studio 17 2022" -A x64`로 한 번 더 시도합니다.
- 탐색기 자동 열기를 끄려면 `Build_VST3.cmd --no-open`.

---

## 6. 설치 — `BattleDJ_Turntable_v2.vst3` 복사

```
C:\Program Files\Common Files\VST3\BattleDJ_Turntable_v2.vst3
```

(VST3는 `.vst3` **폴더 통째로** 넣어야 합니다. 관리자 권한이 없으면 `%APPDATA%\VST3\BattleDJ_Turntable_v2.vst3` 에 넣어도 됩니다.)

### REAPER에서 불러오기

1. REAPER 실행 → `F5` 또는 **Options → Preferences → Plug-ins → VST → Re-scan**
2. **FX Browser** → `HaedamAudio` → **VST3: BattleDJ Turntable v2 (HaedamAudio)**
3. FX 창의 **FX presets / Program**에 프리셋 6종이 그대로 나타납니다.

> REAPER에서 많이 쓰는 방법:
> - **트랙 A(원곡)에 이 플러그인을 인서트 FX로 얹기** → `Deck A = LIVE PASS`(원곡을 그대로 통과) + `Deck B = LOADED FILE`(같은 곡을 불러와 핫큐·스크래치) → 한 FX에서 2-Deck 루틴 완성.
> - 또는 Standalone(`BattleDJ_Turntable_v2_Standalone.exe`)에서 `Deck A = LOADED TRACK`으로 원곡을 직접 재생하며 연습.

---

## 7. 사용법

### 7-1. 노브 (오른쪽 위 2줄 × 4개)

| 줄 | 노브 | 설명 |
|---|---|---|
| Deck B | **DEPTH** | 스크래치 깊이 0.05 – 1.00 s |
| | **CUT** | 크로스페이더 컷 샤프니스 0–100 % (높을수록 가운데만 좁게 열리는 레이저 컷) |
| | **CRACKLE** | 바이닐 히스·팝 0–100 % |
| | **SPEED** | 패턴 속도 분할 `1/4` `1/8` `1/16` `1/8T` (호스트 BPM 동기) |
| Deck A / 믹스 | **DECK A HPF** | 38 Hz ↔ 3.60 kHz 로그 스윕 (Q 1.05) |
| | **BEAT DUCK** | Beat Mute 깊이 0–100 % (기본 58 % ≈ −7.5 dB, 100 % = 완전 뮤트) |
| | **ECHO 1/8** | 1/8 피드백 딜레이 믹스 0–100 % (기본 45 %) |
| | **MASTER GAIN** | 마스터 출력 −24 – +12 dB |

### 7-2. 버튼 / 토글

| 컨트롤 | 위치 | 설명 |
|---|---|---|
| **LOAD AUDIO** | 오른쪽 위 | WAV / AIFF / FLAC / MP3 / OGG 파일을 **Deck A(LOADED TRACK)·Deck B(LOADED FILE) 공용 "Loaded File"** 로 불러옵니다. 현재 프로젝트 샘플레이트로 자동 리샘플, 최대 10분. 불러오면 Deck B 앵커가 첫 핫큐(또는 12 % 지점)로 이동 |
| **LOAD JSON** | 오른쪽 위 | 루틴 설계도 JSON을 읽어 **BPM + Hot Cue 8개 이름/타임스탬프** 적용, Deck B 앵커를 C1으로 점프 |
| **DECK B 소스** | 3분할 | `AHH FORMANT` / `LIVE CAPTURE` / `LOADED FILE` |
| **CAPTURE** | 소스 옆 | 호스트 입력을 최대 2.5초 Live Capture 버퍼에 녹음 (빨간 LED + 진행 바) |
| **ECHO OUT 1/8** | 소스 줄 오른쪽 | Deck B 1/8 피드백 에코아웃 ON/OFF (크로스페이더 컷 뒤에도 잔향이 남음) |
| **DECK A 소스** | 2분할 | `LIVE PASS` (입력 통과) / `LOADED TRACK` (파일 재생) |
| **BEAT MUTE** | Deck A 줄 | 호스트 BPM 기준 "&" 16분(박의 0.5–0.75)에서 Deck A를 물림 |
| **TAPE BRAKE 240ms** | Deck A 줄 | Deck A를 240 ms 동안 감속 정지 (다시 끄면 원 위치에서 재생 재개 / Live는 즉시 라이브로 복귀) |
| **패턴 패드 6개** | `SCRATCH PATTERN` | `MANUAL` `BABY` `CHIRP` `TRANSFORM` `1-CLICK FLARE` `ORBIT` — 활성 패드 파스텔 글로우 |
| **HOT CUES `C1`–`C8`** | `HOT CUES` | **누르고 있으면** 그 큐에서 1배속으로 재생(스탭), **놓으면** 큐 위치로 복귀. 핫큐 패드가 **앵커**에 있으면 왼쪽에 색 막대 표시 |
| **SET CUE** | HOT CUES 헤더 오른쪽 | 한 번 누르면 ARM(테두리 표시) → 다음에 누른 패드에 **현재 Deck B 위치**가 저장됨. 패드 **우클릭**은 언제나 SET |
| **BATTLE CROSSFADER** | 오른쪽 아래 | 가운데 = OPEN(Deck B 열림), 양 끝 = **CUT DECK B**. 드래그하는 동안 수동 페이더로 오버라이드. 패턴 모드에서는 패턴이 자동으로 페이더를 움직이며 UI 캡도 따라 움직임 |
| **DECK B MOTOR** | 턴테이블 아래 | Deck B 모터 START/STOP (브레이크 관성 300 ms) |
| **바이닐 드래그** | 턴테이블 | 레코드를 직접 앞/뒤로 긁기 (마우스 속도 = 재생 속도) |
| **PRESET** | 상단 바 | 공장 프리셋 6종 (VST3 프로그램과 동기) |

### 7-3. Hot Cue 조작 요약

| 동작 | 결과 |
|---|---|
| 패드 **클릭(꾀 누름)** | 앵커 + 플레이헤드가 그 큐로 점프 (다음 스크래치/패턴이 그 지점에서 시작) |
| 패드 **누르고 있기** | 그 큐에서 **1배속 원샷 스탭** 재생(페이더 열림 상태) — 놓으면 큐로 되감김 |
| **MIDI 노트 36–43 (C1–G1)** | 패드와 완전히 동일 (note-on = 누름, note-off = 놓음, 샘플 정확도) |
| **우클릭** 또는 `SET CUE` → 패드 | 현재 Deck B 위치를 그 큐에 저장 |
| `LOAD JSON` | 8개 큐 이름/시간 + BPM을 설계도에서 한 번에 적용 |

### 7-4. 프리셋 6종

| # | 이름 | Pattern | Speed | Depth | Cut | Crackle | Motor | Deck A HPF | Beat Mute | Tape Brake | Echo-Out | Echo Mix |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | **Zombie Groove Tease** | Baby | 1/8 | 0.35 s | 70 % | 15 % | ON | 38 Hz | **ON (58 %)** | OFF | **ON** | 30 % |
| 2 | **Back-Half Scratch Break** | Orbit | 1/8T | 0.28 s | 85 % | 5 % | ON | 187 Hz (35 %) | OFF | OFF | **ON** | 45 % |
| 3 | **90s Boom Bap Chirp** | Chirp | 1/8 | 0.28 s | 85 % | 38 % | ON | 38 Hz | OFF | OFF | OFF | 35 % |
| 4 | **Clean 1-Click Flare** | 1-Click Flare | 1/8 | 0.22 s | 96 % | 0 % | ON | 38 Hz | OFF | OFF | OFF | 30 % |
| 5 | **Tape Stop Echo-Out** | Manual | 1/8 | 0.55 s | 15 % | 15 % | OFF | 38 Hz | OFF | **ON** | **ON** | 45 % |
| 6 | **Clean Manual Scratch** | Manual | 1/8 | 0.30 s | 95 % | 0 % | ON | 38 Hz | OFF | OFF | OFF | 30 % |

- 프리셋을 고르면 Deck B 소스는 `AHH FORMANT`, Deck A는 `LIVE PASS`, Gain은 0 dB로 자동 설정되어 바로 소리가 납니다.
- Manual 계열 프리셋은 크로스페이더를 가운데(OPEN)로 열어 줍니다.
- **핫 큐 이름/시간과 BPM은 프리셋을 바꿔도 유지됩니다.**

### 7-5. `Zombie (feat. DRIP TARKO)` 2-Deck 루틴 워크플로 예시

1. **`LOAD AUDIO`** → `Zombie (feat. DRIP TARKO).mp3` (또는 `Zombie_BattleDJ_Routine.mp3`)
2. **`LOAD JSON`** → `Zombie_BattleDJ_Routine.json` → BPM **140.0**, Hot Cue 8개가 자동으로 들어오고 Deck B가 `C1 DROP SLAM 808 (13.714 s)`로 점프
3. REAPER라면 같은 곡 트랙에 이 플러그인을 FX로 얹고 **`Deck A = LIVE PASS`** → 원곡은 그대로 흐르고, **`Deck B = LOADED FILE`**로 위에 얹는 스크래치
4. 루틴에서 자주 쓰는 노트(예: 38 = 1.25 s, 39 = 16.286 s 등)는 **MIDI 아이템**으로 배치하거나 키보드로 연주 — 노트 번호는 패드 오른쪽 위에 표시됩니다 (`C1`=36 … `C8`=43)
5. 빌드업: **`DECK A HPF`**를 올려 서브를 걷어내고, **`BEAT MUTE`**로 박의 "&"를 비우며, 4박에서 크로스페이더 **컷 + `TAPE BRAKE` + `ECHO OUT`** → 잔향이 사라지는 45 ms 숨 고비 → 드롭에서 HPF/컷 해제
6. 루틴 JSON의 Hot Cue 매핑:

| 패드 | MIDI 노트 | 이름 | 시간 (s) | 역할 |
|---|---|---|---|---|
| C1 | 36 | DROP SLAM 808 | 13.7143 | 드롭 다운비트 / Deck A 루프 시작 |
| C2 | 37 | TIGHT CLAP | 14.5714 | 메인 처프/트랜스폼 톤 |
| C3 | 38 | 808 SUB PUNCH | 15.0000 | 808 서브 펀치 / 테이프 브레이크 소스 |
| C4 | 39 | RING CLAP I | 16.2857 | 울리는 클랩 (트랜스폼·멜로디 처프) |
| C5 | 40 | RING CLAP II | 19.7143 | 오픈 클랩 (베이비 풀백) |
| C6 | 41 | HOOK RING STAB | 26.5714 | 훅 링 스탭 |
| C7 | 42 | HOOK CRASH ACCENT | 122.5714 | 후렴 크래시 강조 |
| C8 | 43 | OUTRO SNAP | 191.1429 | 아웃트로 스네어 스냅 |

### 7-6. JSON Blueprint 형식

`downloads/Zombie_BattleDJ_Routine.json`(v1)과 루틴 v2(`bpm` + `hot_cues`) **둘 다** 읽습니다.

```json
{
  "bpm": 140.0,
  "hot_cues": [
    { "id": 1, "name": "DROP SLAM 808", "time_sec": 13.7143 },
    { "id": 2, "name": "TIGHT CLAP",    "time_sec": 14.5714 }
  ]
}
```

- **BPM 탐색 순서**: `bpm` / `tempo` / `BPM` → `track.detected_bpm` → `track.bpm` → `routine.bpm` → `meta.bpm` → `analysis.bpm` (값이 30–300 사이일 때만 채택)
- **Hot Cue 배열 키**: `hot_cues` / `hotCues` / `cues`
- **각 항목**: `id`(1–8, 숫자 또는 `"C3"` 같은 문자열) · 시간 키는 `time_sec` `timeSec` `time` `position_sec` `pos_sec` `start_sec` `sec` `t` 순으로 탐색 · 이름 키는 `name` `label` `title`
- `drop_sec`도 읽어 메타데이터로 보관. 알 수 없는 키와 부가 정보는 무시합니다.
- 잘못된 JSON / `bpm`·`hot_cues`가 모두 없는 JSON은 상태 패널에 오류 메시지를 표시하고 무시합니다.

### 7-7. 파라미터 (호스트 자동화 가능, 총 18개)

| 파라미터 ID | 이름 | 범위 / 선택지 | 기본값 |
|---|---|---|---|
| `deckAMode` | Deck A Source | Live Pass / Loaded Track | Live Pass |
| `hpfSweep` | Deck A HPF Sweep | 0–1 (38 Hz → 3.60 kHz 로그) | 0 (38 Hz) |
| `beatMute` | Deck A Beat Mute | on/off | off |
| `duckDepth` | Deck A Duck Depth | 0–100 % | 58 % |
| `tapeBrake` | Deck A Tape Brake (240 ms) | on/off | off |
| `deckBSource` | Deck B Source | Ahh Formant / Live Capture / Loaded File | Ahh Formant |
| `pattern` | Scratch Pattern | Manual / Baby / Chirp / Transform / 1-Click Flare / Orbit | Baby |
| `speedDiv` | Speed Division | 1/4, 1/8, 1/16, 1/8T | 1/8 |
| `depthSec` | Scratch Depth | 0.05 – 1.0 s | 0.35 s |
| `cutSharpness` | Cut Sharpness | 0–100 % | 45 % |
| `vinylCrackle` | Vinyl Crackle | 0–100 % | 20 % |
| `motorPlay` | Motor Start / Stop | on/off | on |
| `captureLive` | Capture Live Buffer | on/off | off |
| `echoOut` | Deck B 1/8 Echo-Out | on/off | off |
| `echoMix` | Echo-Out Mix | 0–100 % | 45 % |
| `outputGainDb` | Output Gain | −24 – +12 dB | 0 dB |
| `manualBpm` | Manual BPM | 40 – 220 | 140.0 |
| `syncToHost` | Sync To Host BPM | on/off | on |

### 7-8. 패턴 동작 메모 (지퍼롤 없음)

- **Manual** — 패턴 없이 모터 재생 + 손으로 직접 문지르기. 모터를 끄면 브레이크 후 정지
- **Baby** — 앞으로 긁었다가 그대로 되돌림 (페이더 열림)
- **Chirp** — 앞 스트로크(52 %)만 소리, 되돌릴 때 페이더 닫힘
- **Transform** — 앞 스트로크를 **2덩어리**로 쪼갬 (1/8 분할 = 16분 커트, 1/16 분할 = 32분 커트가 최대)
- **1-Click Flare** — 앞 스트로크 안에서 짧게 한 번 컷(클릭) 후 다시 열고, 되돌릴 때 닫힘
- **Orbit** — 앵커 중심으로 크게 왕복 (앞 구간만 소리)
- 가장 빠른 설정(1/16 분할)에서도 초당 게이트 전환은 **39회 이하**로 측정되었습니다 (64분/128분 지퍼롤 같은 초당 수백 회 전환 없음).

### 7-9. 상태 저장

프로젝트를 저장하면 **모든 파라미터 + 현재 프리셋 + Hot Cue 8개의 이름/시간 + 블루프린트 이름**이 VST3 상태로 보존됩니다.
불러온 **오디오 파일 자체는 프로젝트에 포함되지 않습니다** — 프로젝트를 다시 열면 `LOAD AUDIO`로 같은 파일을 한 번 더 불러오세요 (핫 큐 시간·BPM은 이미 살아 있음).

---

## 8. 자주 겪는 문제

| 증상 | 해결 |
|---|---|
| `Build_VST3.cmd`에서 `CMake was not found` | CMake 3.22+ 설치 + PATH 등록, 또는 VS Installer에서 "C++ CMake tools for Windows" |
| CMake configure 실패 | Visual Studio 2022 **Desktop development with C++** 워크로드 확인 |
| GitHub Actions 실패 | 실행 로그의 빨간 단계 확인 (대부분 JUCE 다운로드 일시 오류 → **Re-run jobs**) |
| REAPER FX 목록에 안 보임 | `...\VST3\BattleDJ_Turntable_v2.vst3\Contents\x86_64-win\...vst3` 구조인지 확인 → **Re-scan** (v1과 다른 플러그인이라 둘 다 설치 가능) |
| `LOAD AUDIO`에서 파일이 안 열림 | 지원: WAV / AIFF / FLAC / MP3 / OGG. 최대 10분. 너무 큰 파일이나 손상된 파일은 상태 패널에 오류 표시 |
| `LOADED FILE`인데 소리가 안 남 | `LOAD AUDIO`를 먼저 했는지, `DECK B MOTOR`가 켜져 있는지, 크로스페이더가 OPEN(가운데)인지 확인 |
| 핫 큐 패드를 눌러도 소리가 작음 | 크로스페이더가 CUT 상태면 컷됩니다. 가운데로 두거나, 패드를 누르는 동안 `BEAT DUCK`으로 Deck A를 비우세요 |
| `LIVE PASS`에서 소리가 안 남 | 호스트가 인서트 FX로 입력을 보내는지(트랙 FX), 모니터링이 켜져 있는지 확인. Standalone에서는 `LOADED TRACK`을 쓰세요 |
| `TAPE BRAKE`가 멈춘 채로 안 돌아옴 | 버튼을 다시 눌러 끄면 120 ms에 걸쳐 원래 속도로 복귀합니다 |
| 스크래치가 너무 빠르다/느리다 | `SPEED`(1/4~1/8T)와 `DEPTH` 조절. 호스트 BPM이 바뀌면 패턴·에코·비트뮤트가 자동으로 따라갑니다 |
| MP3가 안 불러와짐 | 이 빌드는 `JUCE_USE_MP3AUDIOFORMAT=1`이 `CMakeLists.txt`에 들어 있습니다. 소스를 수정했으면 그 정의를 지우지 마세요 |

---

## 9. 기술 노트

- **타깃**: `BattleDJ_Turntable_v2_VST3`, `BattleDJ_Turntable_v2_Standalone` (`juce_add_plugin(... IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE IS_MIDI_EFFECT FALSE COPY_PLUGIN_AFTER_BUILD FALSE VST3_CATEGORIES Fx FORMATS VST3 Standalone VERSION 2.0.0)`)
- **출력 파일명**: JUCE 규칙상 `PRODUCT_NAME`이 `BattleDJ Turntable v2`라 산출물은 `BattleDJ Turntable v2.vst3` / `BattleDJ Turntable v2.exe`. `Build_VST3.cmd`와 Actions가 이를 각각 `BattleDJ_Turntable_v2.vst3`, `BattleDJ_Turntable_v2_Standalone.exe`로 정리합니다.
- **신호 흐름** (`processBlock`, 힙 할당 0회):
  - **Deck A**: 입력/Loaded 파일 → 테이프 브레이크(라이브는 6초 롤링 링 버퍼 되감기, `speed=(1−t)^1.7 @240 ms`) → RBJ 하이패스 바이쿼드(Q 1.05, 30 ms 커트오프 스무딩) → Beat Mute/Duck(1.2 ms 램프) → 합산
  - **Deck B**: Ahh 포먼트 / Live Capture(2.5 s) / Loaded File → 4점 Hermite(Catmull-Rom) → 크랙클 → 12 Hz DC 블로커 → 크로스페이더 게이트(1.2 ms 램프) → 1/8 피드백 딜레이(웻 후치, `fb = 0.15 + 0.70×mix`, 최대 0.90) → 합산
  - **마스터**: 합산 × 15 ms 스무딩 게인. 테일 길이 2.0 s (에코아웃 잔향)
- **BPM/동기**: 호스트 `getBpm()`/`getPpqPosition()`/`getIsPlaying()` 사용(11 ms 스무딩). 호스트가 없거나 `SYNC TO HOST`가 꺼져 있으면 `MANUAL BPM` 사용. 비트뮤트 페이즈는 재생 중인 호스트 PPQ(없으면 내부 비트 클럭) 기준.
- **에코 지연 시간**: `60 / BPM × 0.5` 샘플(140 BPM = 214.3 ms), 3 s 딜레이 라인, 150 ms 글라이드.
- **파일 로드**: `juce::AudioFormatManager::registerBasicFormats()` (WAV·AIFF·FLAC·OGG·MP3) → `AudioFormatReader::read` → 현재 샘플레이트로 Hermite 리샘플 → `BattleDJLoadedAudio`(L/R float + 길이 + 원래 레이트). 메시지 스레드에서 `new` 후 `SpinLock`으로 교체, 오디오 스레드는 `ScopedTryLock`으로 포인터만 읽음. 옛 버퍼는 `loadedHistory`에 남겨 오디오 스레드에서 해제가 일어나지 않게 함. `prepareToPlay`에서 프로젝트 샘플레이트가 바뀌면 자동 리샘플.
- **JSON 파서**: `juce::JSON::parse(text, var)` → `DynamicObject`/`Array` 탐색만 사용(외부 라이브러리 없음). 오류 메시지 포함 결과 구조체는 에디터 없이 단위 테스트 가능.
- **UI 스레드 통신**: 전부 `std::atomic` (락 없음). `uiHoldMask`(패드 비트마스크)·`setCueArmed`·`pendingCueJump`·`hotCueSec[8]` 등. 에디터는 60 Hz 타이머로 턴테이블·크로스페이더를 다시 그리고, ~10 Hz로 전체 리페인트(노브 값 리드아웃).
- **라이선스**: JUCE 8은 개인/비상업 용도 AGPLv3 무료, 배포 전 <https://juce.com/legal/> 조건 확인.

---

## 10. 빌드 검증 상태

이 프로젝트는 **JUCE 8.0.15 + Clang(zig 0.17.1) Linux** 환경에서 CMake로 실제 **컴파일·링크**하여 `BattleDJ_Turntable_v2_VST3`와 `BattleDJ_Turntable_v2_Standalone` 두 타깃이 끝까지 빌드되는 것을 확인했습니다. 우리 소스(`Source/*.cpp`)에서 컴파일 경고는 0건입니다.
Windows용 `.vst3` 번들 생성(MSVC)과 REAPER 로드·실시간 재생은 이 Linux 제작 환경에서 확인할 수 없어 **미검증**이며, 동일 소스·CMake 설정을 GitHub Actions(방법 A) 또는 `Build_VST3.cmd`(방법 B)에서 빌드하게 됩니다.

### 자동 C++ 테스트 — **164 / 164 통과** (프로세서를 실제 컴파일해 링크한 하네스)

- **플러그인/프리셋**: `getName()`, `getNumPrograms()==6`, 6개 프리셋 이름, 파라미터 18개 존재, 패턴 6·스피드 4·소스 선택지 개수 확인
- **프리셋 렌더 6종 (Deck B Ahh, 1.07 s)**: RMS 0.16–0.37, 피크 ≤ 1.19, 전부 유한 · 프리셋이 Beat Mute/HPF/Echo/Tape Brake 파라미터에 반영됨
- **Blueprint JSON (`downloads/Zombie_BattleDJ_Routine.json`)**:
  - `ok=1`, BPM **140.0000**, 8개 큐 전부 파싱 — C1 `DROP SLAM 808` 13.7143 / C2 `TIGHT CLAP` 14.5714 / C3 `808 SUB PUNCH` 15.0000 / C4 `RING CLAP I` 16.2857 / C5 `RING CLAP II` 19.7143 / C6 `HOOK RING STAB` 26.5714 / C7 `HOOK CRASH ACCENT` 122.5714 / C8 `OUTRO SNAP` 191.1429, `drop_sec` 13.7143
  - 루트 `bpm` + `hot_cues` 형식(128.5 BPM, id/`time` 키) 파싱, 오류 JSON 3종 거부
  - `importBlueprintFile`: BPM 파라미터 140.0 설정, 8개 큐 이름/시간 적용, 블루프린트 라벨·상태 메시지, 파일 없음/깨진 JSON 거부
- **오디오 파일 로드**: 실제 `Zombie_BattleDJ_Routine.mp3` → **25.757 s** 로드(MP3 디코딩 확인) / 생성 WAV 2.000 s / **AIFF 0.5 s** / **FLAC 0.5 s** / 깨진 오디오 거부 / `prepareToPlay(44100)` 후 자동 리샘플(길이 2.0000 s 유지)
- **Deck B Loaded File + Hot Cue**:
  - JSON 적용 직후 앵커가 C1(0.50 s)로 점프, 앵커 인덱스 0
  - 패드 누름 → C3(1.25 s)에서 1배속 전진(1.2553 → 1.2766 s, 4블록 = +0.0267 s 정확), 스탭 RMS 0.275; 놓으면 1.2500 s로 복귀
  - MIDI 노트 36 → C1 스탭, note-off → 복귀; **MIDI 노트 43을 블록 100번 샘플에 넣으면 그 전 샘플은 무음, 그 뒤부터 소리**(샘플 정확도); 노트 43 = C8
  - `SET CUE`(현재 위치 저장) → `CUE 6` 이름으로 저장, 값 일치
  - 패턴 모드(Baby)에서 MIDI 큐(38) → 앵커 이동 + 해당 오프셋에서 스탭(RMS 0.15)
- **Deck A Live Pass + HPF**: HPF 0 → 1 kHz 통과비 **1.0010** (유니티); HPF 100 % → 커트오프 **3600.0 Hz**, 1 kHz 통과비 0.0776 (약 −22 dB), 60 Hz 0.00027; HPF 50 % → **369.9 Hz**, 통과비 1.0725
- **Beat Mute / Duck**: 140 BPM에서 박의 `[0.05–0.45]` 게인 1.001 / **`[0.56–0.72]` 0.007 (완전 뮤트)** / `[0.80–0.97]` 1.001; 깊이 58 % → 0.421; OFF → 1.001
- **Tape Brake (Loaded Track)**: 240 ms 동안 위치 전진 0.0889 s (이론치 일치) → 정지 유지(위치 변화 < 1 ms, RMS 0.0013) → 해제 후 0.32 s에 0.208 s 전진·RMS 0.197
- **Tape Brake (Live Pass)**: 440 Hz 입력 유니티(0.3536) → 브레이크 후 0.0021 → 해제 후 0.3559 복귀
- **1/8 Echo-Out**: 크로스페이더 컷 직후 드라이 누출 0.00000, 1/8 지연 전 창 무음, 첫 탭(171–220 ms) RMS **0.0765**, 두 번째 탭(384–428 ms) **0.0459** (피드백 감쇠), ~4 s 후 0.000001; `ECHO OUT` OFF면 완전 드라이
- **휴먼 프레이징 검증**: 1/16 분할(140 BPM) 기준 초당 게이트 전환 Manual 0 / Baby 0 / Chirp 19 / Transform 19 / 1-Click Flare 39 / Orbit 18 → **지퍼롤 없음**
- **극단 설정 스윕**: 패턴 6 × 스피드 4 (depth 1.0 s, cut 100 %, crackle 100 %, gain +12 dB, HPF 100 %, beat mute 100 %, echo 100 %) + 로드 파일 극단 → 전부 유한, 최대 피크 12.014
- **크로스페이더/캡처**: 컷 → RMS 0.000, CUT LED 점등; 가운데 → 0.320; Live Capture 진행률 53.3 %(1.33 s) → 100 % 자동 정지 → 캡처 버퍼 스크래치 RMS 0.353
- **상태 저장/복원**: 프리셋 1(Orbit·1/8T·HPF 0.35·Echo ON) + Zombie 큐 8개 + SET 큐 복원 확인
- **엔드투엔드**: `Zombie_BattleDJ_Routine.mp3` + `Zombie_BattleDJ_Routine.json` → 앵커 13.7143 s(C1) → MIDI 39로 `RING CLAP I` 16.2910 s 스탭(활성 큐 3), note-off 해제

### 헤드리스 UI 렌더 (실제 에디터를 그려 PNG로 저장)

- `downloads/battledj_vst3_v2_ui_preview.png` — Zombie MP3 + JSON 로드 상태, 프리셋 **Zombie Groove Tease** (Beat Mute ON · Echo Out ON)
- `downloads/battledj_vst3_v2_ui_preview_scratch.png` — **Back-Half Scratch Break** (Deck A HPF 187 Hz · Echo 45 % · C2 패드 눌림 표시)
- `downloads/battledj_vst3_v2_ui_preview_brake.png` — **Tape Stop Echo-Out** (Tape Brake + Echo Out 점등, Motor OFF)

### 미검증 항목

- Windows MSVC 빌드로 `.vst3` 번들 생성 (`Build_VST3.cmd` / GitHub Actions)
- REAPER·Cubase 등에서 VST3 스캔, 에디터 표시, 파일 다이얼로그(`FileChooser` 네이티브 대화상자), 실시간 오디오 장치 재생
