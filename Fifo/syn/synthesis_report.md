# JbFifo 합성 및 타이밍 보고서

> 이 문서는 SRAM 외부 포트 분리 이전의 합성 결과 기록이다.
> 현재 JbFifo는 외부 SRAM 포트를 가지며, 최신 원문은 build/area.rpt와
> build/timing.rpt이다. 아래의 면적·타이밍 수치는 이전 구조에 해당한다.

작성일 2026-11-19

## 분석 조건

| 항목 | 적용값 |
| --- | --- |
| 최상위 | JbFifo, W=32, D=256 |
| 메모리 선택 | src/jbfifo.h의 hls_mem singleport |
| SRAM | 128×32 1RW 블랙박스 2개 |
| 목표 주기 | 1000 ps = 1 ns, 1 GHz |
| 표준셀 라이브러리 | ASAP7 RVT, CCS SS |
| Liberty | /opt/xls/pdk/asap7/lib/asap7-sc7p5t_rev28_rvt-ccs_ss_SS.lib |
| 합성 | Yosys 0.69+154, flatten, dfflibmap, ABC |
| 타이밍 분석 | OpenSTA 3.2.0 |
| XLS 지연 모델 | asap7_rvt |
| FDO | 이번 보고서의 RTL 생성에는 false |
| I/O 지연 | 데이터 입력·출력 각각 400 ps, 클럭 주기의 40%. rstn 제외 |
| 클럭 | ideal, clock-gating setup/hold 설정 0 ps |
| 배선 | 배치·배선 및 추출 기생성분 미적용 |

SRAM 배열은 시뮬레이션 전용이다. 합성 결과에는 컨트롤러, SRAM 포트
어댑터, 클럭 게이팅 및 2개의 SRAM 블랙박스 인스턴스가 포함된다.
SRAM 면적과 내부 타이밍 아크는 보고서의 계산 범위에서 제외된다.
시뮬레이션 모델의 negedge 읽기 출력 지연도 현재 STA의 SRAM 아크에는
반영되지 않는다.

## 면적

| 항목 | 결과 |
| --- | ---: |
| 표준셀 면적 | 122.442840 |
| 플립플롭 면적 | 63.685440 |
| 표준셀 수 | 1,029 |
| 플립플롭 | 168 |
| 래치 | 2 |
| 조합·버퍼·인버터 셀 | 859 |
| SRAM 블랙박스 | 2 |

면적 수치는 Liberty의 cell area 단위를 따른다. 배치 후 core/die 면적은
계산하지 않았다. Yosys 원문은 총 1,037개를 표시하며, 이 값에는 표준셀
1,029개, SRAM 블랙박스 2개와 $scopeinfo 메타데이터 6개가 포함된다.

## 타이밍

| 항목 | 결과 |
| --- | ---: |
| 목표 주기 | 1000 ps |
| OpenSTA 최소 주기 추정 | 569.90 ps |
| OpenSTA Fmax 추정 | 1754.68 MHz |
| max/setup WNS | 0.00 ps |
| max/setup TNS | 0.00 ps |
| min 검사 최악 slack | +77.17 ps |
| 보고된 데이터 hold 경로 slack | +77.17 ps |
| 최악 slew | 360.69 ps |
| slew 제한 | 320.00 ps |
| slew slack | -40.69 ps |
| 보고된 최대 capacitance | 4.95 |
| 해당 capacitance 제한 | 23.04 |

최소 주기와 Fmax는 현재 제약과 모델에 대한 OpenSTA 추정이다. SRAM
아크와 배선 기생성분이 빠져 있어 전체 SRAM FIFO의 동작 주파수로
확정할 수 없다.

setup 경로는 din_valid 입력에서 클럭 게이팅 래치 _1939_로 이어진다.
입력 지연 400 ps를 포함한 도착 시간은 661.56 ps이고, falling edge
500 ps 이후 161.56 ps의 time borrowing이 보고되어 slack이 0 ps로 계산됐다.

min 검사의 최악 slack은 +77.17 ps이다. 보고된 데이터 hold 경로는
플립플롭 _1875_의 출력에서 같은 플립플롭의 입력까지 92.69 ps이고,
요구 시간 15.52 ps에 대해 +77.17 ps의 여유가 있다.

rstn은 set_input_delay 대상에서 제외했다. 리셋 해제의 클럭 기준
도착 시간은 제약하지 않았으므로 이번 보고서에는 리셋 recovery/removal
여유가 포함되지 않는다.

slew 위반은 _1123_/A2에서 발생했다. 따라서 현재 결과에는 slew 위반이 존재한다. 라이브러리 로딩 시 일부 output-port timing
group에 대한 Warning 1212도 출력되었다.

## 재현 및 원문

프로젝트 루트에서 실행한다.

```sh
make -C syn IO_DELAY_PERCENT=40 sta
```

- 면적 원문은 build/area.rpt
- setup, hold, recovery/removal 및 전기적 제한 원문은 build/timing.rpt
- 매핑된 넷리스트는 build/JbFifo_mapped.v
- SRAM 포트 선언은 build/sram_blackboxes.v
- 합성 로그는 build/yosys.log

OpenROAD 실행 파일은 현재 환경에서 확인되지 않아 OpenSTA로 실행했다.
같은 STA Tcl을 OpenROAD에서 실행하는 대상은 syn/Makefile의 openroad-sta이다.

이번 실행은 Yosys 전체 합성과 STA를 다시 수행했다. Yosys ABC의
매핑 목표는 기존 1000 ps이고, 입력·출력 40% 제약은 STA에 적용했다.
내부 레지스터 간 경로에 일괄 200 ps 목표를 적용하지 않았다.
set_input_delay 및 set_output_delay에 min/max를 구분하지 않아
데이터 입력·출력의 setup과 hold 분석 모두에 400 ps가 적용된다.
rstn에는 입력 지연을 적용하지 않는다.
