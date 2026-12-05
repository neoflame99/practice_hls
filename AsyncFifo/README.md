# AsyncFifo

## 1. 기능

AsyncFifo는 서로 비동기인 쓰기 클럭 `wclk`와 읽기 클럭 `rclk` 사이에서 데이터를 입력 순서대로 전달한다. 두 클럭은 주기와 위상이 서로 달라도 된다. 쓰기 도메인은 빈 저장 슬롯이 있을 때 워드를 받아들이고, 읽기 도메인은 읽을 수 있는 워드를 출력 레지스터로 가져온 뒤 소비자가 받을 때까지 보관한다. 데이터 폭 `W`는 파라미터이며, 검증과 합성 결과는 `W=32` 기준이다.

| 도메인 | SystemC 인터페이스 | RTL 인터페이스 | 동작 |
| --- | --- | --- | --- |
| 쓰기 | `ch_din`, `wclk`, `wrstn` | `din`, `din_valid`, `din_ready`, `wclk`, `wrstn` | `wclk` 상승 에지에서 valid와 ready가 모두 1이면 워드를 저장한다. |
| 읽기 | `ch_dout`, `rclk`, `rrstn` | `dout`, `dout_valid`, `dout_ready`, `rclk`, `rrstn` | `rclk` 상승 에지에서 valid와 ready가 모두 1이면 워드를 전달한다. |
| 상태 | `o_full`, `o_empty` | `o_full`, `o_empty` | `o_full`은 쓰기 도메인에서, `o_empty`는 읽기 도메인에서 갱신한다. |

- **포인터 동기화.** 각 도메인은 3비트 Binary 포인터로 자기 쪽 저장 주소를 지정한다. 워드를 쓰거나 배열에서 읽어올 때 포인터를 한 칸 전진시키며, 상대 도메인에는 Gray 포인터를 2단 동기화기를 거쳐 전달한다. 연속된 소스 포인터 값은 7에서 0으로 돌아갈 때도 Gray 비트 하나만 바뀐다. 페이로드는 저장 배열을 통해 전달된다.
- **Full과 empty.** 배열은 8슬롯이며, 한 슬롯을 비워 full과 empty를 구분하므로 배열 용량은 7워드다. 쓰기 쪽에서 갱신된 쓰기 포인터의 다음 주소가 동기화된 읽기 포인터와 같으면 full이다. 읽기 쪽에서 갱신된 읽기 포인터가 동기화된 쓰기 포인터와 같으면 배열이 empty다. 상대 포인터가 동기화기를 거치므로 상태 해제 시점은 두 클럭의 관계에 따라 달라진다.
- **출력 대기와 backpressure.** 읽기 포인터는 배열에서 출력을 위해 워드를 가져올 때 전진한다. 가져온 워드는 소비자가 받을 때까지 출력 레지스터에 보관되므로 `o_empty=1`인 동안에도 RTL의 `dout_valid=1`일 수 있다. 소비자는 `dout_valid`로 전송 가능 여부를 판단한다. DUT에 보관할 수 있는 미전달 워드는 배열 7개와 출력 대기 1개를 합해 8개다.
- **리셋.** `wrstn`과 `rrstn`은 active-low 비동기 리셋이다. 현재 검증은 두 도메인을 초기화한 뒤 트래픽을 시작하는 조건을 사용한다.

## 2. `src` 구성

| 파일 | 역할 |
| --- | --- |
| [src/asyncfifo.h](src/asyncfifo.h) | `AsyncFifo<W>` SystemC 모델이다. `write()`는 입력 채널의 `PopNB()`로 받은 워드를 저장하고, `read()`는 `rdat`와 `is_pending`으로 출력 대기 워드를 관리하며 `PushNB()`로 전달한다. 두 프로세스가 각 도메인의 포인터, 동기화기, 상태를 관리한다. |
| [src/gray_code.h](src/gray_code.h) | 고정 폭 `ac_int`용 `bin2gray()`와 `gray2bin()`을 제공한다. Binary에서 Gray로 바꿀 때는 `b ^ (b >> 1)`, 역변환에는 시프트와 누적 XOR를 사용한다. |

## 3. 검증 리스트 및 환경

`cveri`는 SystemC, UVM-SystemC, MatchLib Connections FAST_SIM, AC Types를 사용하며 CMake와 CTest로 실행한다. 쓰기·읽기 UVM 시퀀서와 드라이버가 각각 자극을 공급한다. 모니터가 전달한 완료 트랜잭션을 scoreboard에 넣고 데이터, 순서, 전송 개수, 최종 미처리 워드 수를 검사한다. 공통 케이스는 [AsyncFifoTests.cmake](cveri/cmake/AsyncFifoTests.cmake)에 등록되어 있다.

| CTest 케이스 | `wclk` / `rclk` (ps) | Seed | 검증 내용 |
| --- | ---: | ---: | --- |
| `asyncfifo_order_fast_write` | 600 / 800 | — | 중복 데이터를 포함한 128워드의 순서와 최종 empty |
| `asyncfifo_order_fast_read` | 1000 / 600 | — | 읽기가 더 빠른 조건에서 같은 순서 테스트 |
| `asyncfifo_full_fast_write` | 600 / 800 | — | 11번째 쓰기 차단, 읽기 후 재개, 최종 11워드 drain |
| `asyncfifo_full_fast_read` | 1000 / 600 | — | 읽기가 더 빠른 조건에서 같은 포화 테스트 |
| `asyncfifo_random_nominal` | 1000 / 800 | 101 | 16회 fill/stall/drain, 총 176워드 |
| `asyncfifo_random_fast_write` | 640 / 760 | 202 | 쓰기가 더 빠른 조건에서 같은 랜덤 시나리오 |
| `asyncfifo_random_fast_read` | 920 / 420 | 303 | 읽기가 더 빠른 조건에서 같은 랜덤 시나리오 |

랜덤 테스트는 32비트 페이로드, 전송 사이의 0–12 로컬 클럭 주기 간격, 느린 쪽 클럭의 8–32주기 길이의 쓰기 차단 관찰 구간을 바꾼다. Full과 empty는 예상 상태에 제한 시간 내 도달하는지 확인한다. 포화 테스트에서 미회수 워드 10개는 **DUT 내부 8개와 FAST_SIM 입출력 채널 각 1개**를 합한 값이다.

## 4. SystemC 검증 실행 방법

프로젝트 루트에서 실행한다. CMake 3.21 이상과 C++17 컴파일러가 필요하다.

```sh
cmake -S cveri -B cveri/build
cmake --build cveri/build --parallel
ctest --test-dir cveri/build --output-on-failure
```

라이브러리 설치 경로가 기본값과 다르면 configure 시 `SYSTEMC_HOME`, `UVM_SYSTEMC_HOME`, `CONNECTIONS_HOME`, `AC_TYPES_HOME`을 `-D` 옵션으로 지정할 수 있다. 특정 클럭과 seed로 재현하려면 실행 파일에 테스트명, 쓰기 주기, 읽기 주기, seed를 순서대로 준다. 주기 상한은 각각 1000 ps와 800 ps다.

```sh
cveri/build/asyncfifo_testbench AsyncFifoRandomTest 640 760 202
```

SystemC CTest 결과는 **7/7 통과**다.

## 5. RTL 구현 및 합성 조건

[AsyncFifo.sv](rtl/AsyncFifo.sv)에 포인터 갱신, Gray 변환, full·empty 판정, 2단 동기화기, 저장 배열과 출력 대기 레지스터가 모두 들어 있다. 합성과 RTL 검증은 이 단일 DUT 파일을 사용한다.

아래 클럭과 I/O 지연은 셀 매핑과 STA에 사용하는 조건이며, 기준 문서와 적용 제약은 [const_asyncfifo.md](rtl/constraint/const_asyncfifo.md) 및 [asyncfifo.sdc](rtl/constraint/asyncfifo.sdc)에 있다.

| 도메인 | 공칭 주기 | Derating | 적용 주기 | 입력 지연 | 출력 지연 |
| --- | ---: | ---: | ---: | ---: | ---: |
| `wclk` | 1000 ps | 0.7 | 700 ps | 245 ps | 245 ps |
| `rclk` | 800 ps | 0.7 | 560 ps | 196 ps | 196 ps |

I/O 지연은 도메인별 적용 주기의 35%를 min과 max에 동일하게 사용한다. SDC에서 두 클럭은 비동기 그룹으로 분리한다. Yosys/ABC 매핑의 지연 목표는 더 짧은 적용 주기인 560 ps다. 공정 라이브러리 선택 기준은 ASAP7 RVT로 먼저 평가하고 RVT에 타이밍 위반이 있을 때 LVT를 검토하는 것이다.

## 6. Yosys 합성 결과

32비트 RTL을 Yosys/ABC로 매핑하고 OpenSTA로 분석한 결과다. 면적은 Liberty 셀 면적의 합이며, 8×32비트 저장 배열과 32비트 출력 레지스터를 포함한다.

| 라이브러리 | 셀 수 | 셀 면적 | `wclk` setup slack | `rclk` setup slack | 최악 hold slack |
| --- | ---: | ---: | ---: | ---: | ---: |
| ASAP7 RVT SS | 1295 | 183.649680 | +178.83 ps | +81.34 ps | +71.92 ps |
| ASAP7 LVT SS | 1307 | 184.218300 | +261.95 ps | +164.10 ps | +50.61 ps |

RVT와 LVT 모두 setup·hold TNS가 0.00 ps였으며, 보고된 최대 slew·capacitance 위반은 0건이었다. 제약 문서의 라이브러리 선택 기준을 충족하는 결과는 RVT다. [syn/Makefile](syn/Makefile)의 현재 기본값은 LVT이므로 RVT 결과 재현 시 명시적으로 지정한다.

```sh
make -C syn sta BUILD_DIR=build/rvt-inline \
  LIBERTY="${XLS_HOME:-/opt/xls}/pdk/asap7/lib/asap7-sc7p5t_rev28_rvt-ccs_ss_SS.lib"
```

RVT 산출물은 [타이밍 보고서](syn/build/rvt-inline/timing.rpt), [면적 보고서](syn/build/rvt-inline/area.rpt), [매핑 넷리스트](syn/build/rvt-inline/AsyncFifo_mapped.v)이며, LVT 결과는 [타이밍 보고서](syn/build/lvt-inline/timing.rpt)와 [면적 보고서](syn/build/lvt-inline/area.rpt)에 있다. 분석은 배치·배선 전 ideal clock과 SS 코너를 기준으로 한다. 비동기 클럭 간 경로와 도착 시간이 지정되지 않은 외부 리셋 해제는 이 STA의 검증 범위 밖이다.

## 7. RTL 검증 환경 및 보고

[asyncfifo_top.sv](rtlveri/asyncfifo_top.sv)가 32비트 RTL을 묶고, Verilator가 SystemC 모듈로 변환한다. [AsyncFifoRtl.h](rtlveri/AsyncFifoRtl.h)가 RTL ready/valid 포트를 공통 UVM-SystemC 테스트벤치의 Connections 채널에 연결한다. 어댑터는 입력을 각 도메인의 하강 에지에서 구동하고 상승 에지에서 핸드셰이크를 관측한다. 읽기 backpressure 동안 `dout_valid`와 `dout`이 유지되는지도 검사한다. 보고서 생성기는 RTL 핀에서 집계한 전송 수와 UVM scoreboard의 전송 수를 대조한다.

SystemC 검증 의존성에 더해 Verilator, `verilator_coverage`, Python 3.9 이상이 필요하다. 프로젝트 루트에서 다음 명령으로 전체 회귀와 커버리지 병합을 실행한다.

```sh
cmake -S rtlveri -B rtlveri/build
cmake --build rtlveri/build --target check --parallel
```

Verilator/UVM 회귀는 **7/7 통과**했고, UVM warning·error·fatal은 모두 0건이었다. 전체 RTL 핸드셰이크는 쓰기와 읽기 각각 806건으로 scoreboard 집계와 일치했다.

| 커버리지 | 관측 결과 |
| --- | ---: |
| Line | 8/8 (100.0%) |
| Branch | 8/8 (100.0%) |
| Expression | 8/8 (100.0%) |
| Toggle | 876/878 (99.8%) |
| 기능 커버리지, 읽기·쓰기 포트별 `VALID × READY` | 8/8 (100.0%) |

[통합 검증 보고서](rtlveri/build/coverage/REPORT.md)에는 테스트별 전송 수, 파일별 RTL 커버리지, 핸드셰이크별 hit 수가 있다. [JUnit 로그](rtlveri/build/coverage/ctest.xml)와 [LCOV 데이터](rtlveri/build/coverage/merged.info)도 생성된다. 이 회귀의 범위는 초기 리셋 이후의 디지털 RTL 기능이다. 동작 중 리셋, 물리 CDC 및 타이밍 sign-off는 별도 검증 항목이다.
